// Microphone pitch verification and sampled encoder diagnostics. No calibration writes.
// This is a classic script so the control page still opens directly from a local file.
(function (root) {
  'use strict';

  const finite = Number.isFinite;
  const E4_HZ = 440 * 2 ** (-5 / 12), SCALE_MM = 647.7;
  const MG996R_SECONDS_PER_DEGREE = 0.19 / 60;
  const expectedFret = fret => ({hz: E4_HZ * 2 ** (fret / 12), nutMm: SCALE_MM * (1 - 2 ** (-fret / 12))});
  const median = values => {
    if (!values.length) return null;
    const a = [...values].sort((x, y) => x - y), i = Math.floor(a.length / 2);
    return a.length % 2 ? a[i] : (a[i - 1] + a[i]) / 2;
  };
  const percentile = (values, p) => {
    if (!values.length) return 0;
    const a = [...values].sort((x, y) => x - y);
    return a[Math.min(a.length - 1, Math.floor((a.length - 1) * p))];
  };
  const cents = (hz, target) => 1200 * Math.log2(hz / target);
  const noteName = hz => {
    if (!(hz > 0)) return '—';
    const midi = Math.round(69 + 12 * Math.log2(hz / 440));
    const names = ['C', 'C♯', 'D', 'D♯', 'E', 'F', 'F♯', 'G', 'G♯', 'A', 'A♯', 'B'];
    return names[((midi % 12) + 12) % 12] + (Math.floor(midi / 12) - 1);
  };

  function abortError(reason = 'Stopped') {
    const error = new Error(String(reason)); error.name = 'AbortError'; return error;
  }
  function check(signal) { if (signal?.aborted) throw abortError(signal.reason?.message || signal.reason || 'Stopped'); }
  function sleep(ms, signal) {
    check(signal);
    return new Promise((resolve, reject) => {
      const stop = () => { clearTimeout(timer); reject(abortError(signal.reason?.message || signal.reason || 'Stopped')); };
      const timer = setTimeout(() => { signal?.removeEventListener('abort', stop); resolve(); }, ms);
      signal?.addEventListener('abort', stop, {once: true});
    });
  }

  // YIN-style normalized difference, independent of the expected note. Choosing a note
  // near the target before estimation would hide real wrong notes and octave errors.
  function detectPitch(input, sampleRate) {
    if (!input || input.length < 1024 || !(sampleRate > 0)) return {hz: null, confidence: 0, rms: 0, clip: 0};
    const factor = Math.max(1, Math.floor(sampleRate / 16000));
    const n = Math.floor(input.length / factor), data = new Float64Array(n);
    let mean = 0, sum = 0, clipped = 0;
    for (let i = 0; i < input.length; i++) { mean += input[i]; if (Math.abs(input[i]) >= 0.98) clipped++; }
    mean /= input.length;
    for (let i = 0; i < input.length; i++) sum += (input[i] - mean) ** 2;
    const rms = Math.sqrt(sum / input.length), clip = clipped / input.length;
    if (rms < 0.001) return {hz: null, confidence: 0, rms, clip};
    for (let i = 0; i < n; i++) {
      let value = 0;
      for (let j = 0; j < factor; j++) value += input[i * factor + j] - mean;
      data[i] = value / factor;
    }
    const rate = sampleRate / factor;
    const low = Math.max(2, Math.floor(rate / 2000));
    const high = Math.min(Math.floor(rate / 45), Math.floor(n / 2) - 1);
    const window = Math.min(1536, n - high - 1), difference = new Float64Array(high + 1);
    if (window < 256 || high <= low) return {hz: null, confidence: 0, rms, clip};
    let running = 0, best = Infinity, bestLag = -1;
    difference[0] = 1;
    for (let lag = 1; lag <= high; lag++) {
      let d = 0;
      for (let i = 0; i < window; i++) { const e = data[i] - data[i + lag]; d += e * e; }
      running += d;
      difference[lag] = running > 0 ? d * lag / running : 1;
      if (lag >= low && difference[lag] < best) { best = difference[lag]; bestLag = lag; }
    }
    if (best > 0.18 || bestLag < 0) return {hz: null, confidence: 0, rms, clip};
    const valleys = [];
    for (let i = low + 1; i < high; i++) {
      if (difference[i] <= difference[i - 1] && difference[i] <= difference[i + 1]) {
        const a = difference[i - 1], b = difference[i], c = difference[i + 1], d = a - 2 * b + c;
        const shift = d > 1e-12 ? Math.max(-0.5, Math.min(0.5, (a - c) / (2 * d))) : 0;
        // Compare interpolated valley depths. Raw integer-lag minima unfairly favor
        // a multiple of the period at high notes or with strong upper harmonics.
        const score = Math.max(0, b - (d > 1e-12 ? (a - c) ** 2 / (8 * d) : 0));
        valleys.push({lag: i + shift, score, raw: b});
      }
    }
    if (!valleys.length) return {hz: null, confidence: 0, rms, clip};
    const threshold = Math.min(0.15, Math.min(...valleys.map(v => v.score)) * 1.5 + 0.008);
    const valley = valleys.find(v => v.score <= threshold && v.raw <= 0.18);
    if (!valley) return {hz: null, confidence: 0, rms, clip};
    const hz = rate / valley.lag;
    return {hz: hz >= 45 && hz <= 2000 ? hz : null, confidence: Math.max(0, Math.min(1, 1 - valley.raw)), rms, clip};
  }

  function assess(frames, expected, options = {}) {
    const noise = Math.max(0.0001, options.noise || 0.0001), floor = Math.max(0.003, noise * 2.5);
    const peak = Math.max(0, ...frames.map(x => x.rms || 0));
    const clipping = frames.filter(x => x.clip > 0.01).length;
    const valid = frames.filter(x => finite(x.hz) && x.hz > 0 && x.confidence >= 0.85 && x.rms >= floor && x.clip <= 0.01);
    const base = {hz: null, note: null, cents: null, samples: valid.length, totalFrames: frames.length, peakRms: peak, status: 'NO CLEAR NOTE'};
    if (clipping > frames.length * 0.2 && frames.length) return {...base, status: 'MIC CLIPPING'};
    if (valid.length < 5 || peak < noise * 2.5) return base;
    const hz = 2 ** median(valid.map(x => Math.log2(x.hz)));
    const errors = valid.map(x => cents(x.hz, hz));
    const stable = errors.filter(x => Math.abs(x) <= 25).length / valid.length;
    const spread = percentile(errors, 0.9) - percentile(errors, 0.1);
    const result = {...base, hz, note: noteName(hz), confidence: median(valid.map(x => x.confidence)), stableFraction: stable, spreadCents: spread};
    if (stable < 0.7 || spread > 40) return {...result, status: 'UNSTABLE'};
    if (!(expected > 0)) return {...result, status: 'REFERENCE'};
    const error = cents(hz, expected), tolerance = options.tolerance || 20;
    const status = Math.abs(error) <= tolerance ? 'PASS' : Math.abs(Math.abs(error) - 1200) <= 50 ? 'WRONG OCTAVE' : error > 0 ? 'SHARP' : 'FLAT';
    return {...result, cents: error, differenceHz: hz - expected, status};
  }

  class OnsetDetector {
    constructor(){this.previous=0;this.floor=0.0005;this.lastTime=-Infinity;this.lastOnset=-Infinity;}
    push(rms,t){
      if(t<=this.lastTime)return null;
      this.lastTime=t;const rise=rms-this.previous;
      const hit=t-this.lastOnset>=70&&rms>Math.max(0.004,this.floor*3)&&rise>Math.max(0.0025,this.previous*0.3);
      if(rms<this.floor*2||this.previous===0)this.floor=this.floor*0.98+Math.min(rms,0.01)*0.02;
      this.previous=rms;
      if(!hit)return null;
      this.lastOnset=t;return {t,rms,rise};
    }
  }
  class Microphone {
    constructor(options = {}) {
      this.clock = options.clock || (() => performance.now());
      this.frame = options.onFrame || (() => {}); this.lost = options.onLost || (() => {});
      this.stream = this.context = this.source = this.analyser = this.timer = null;
      this.frames = []; this.generation = 0;
      this.fast=Boolean(options.fast);this.onsets=new OnsetDetector();
      this.startTimeoutMs=options.startTimeoutMs||3000;
    }
    get ready() {
      return Boolean(this.stream && this.context?.state === 'running' && this.stream.getAudioTracks().some(t => t.readyState === 'live'));
    }
    async enable(deviceId = '') {
      const generation = ++this.generation;
      await this.close(false);
      if (!root.navigator?.mediaDevices?.getUserMedia) throw new Error('Microphone access is unavailable. Open this page in Chrome/Edge from a local file or localhost.');
      const AudioContext = root.AudioContext || root.webkitAudioContext;
      if (!AudioContext) throw new Error('Web Audio is unavailable in this browser.');
      const stream = await root.navigator.mediaDevices.getUserMedia({audio: {
        echoCancellation: false, noiseSuppression: false, autoGainControl: false, channelCount: 1,
        ...(deviceId ? {deviceId: {exact: deviceId}} : {})
      }, video: false});
      if (generation !== this.generation) { stream.getTracks().forEach(t => t.stop()); throw abortError('Microphone request cancelled'); }
      try {
        this.stream = stream; this.context = new AudioContext();
        let resumeTimer;
        try{await Promise.race([this.context.resume(),new Promise((resolve,reject)=>{resumeTimer=setTimeout(()=>reject(new Error('Audio input did not start. Keep this tab visible and click Enable microphone again.')),this.startTimeoutMs);})]);}
        finally{clearTimeout(resumeTimer);}
        if(this.context.state!=='running')throw new Error('Browser audio input is suspended. Click Enable microphone again.');
        if (generation !== this.generation) throw abortError('Microphone request cancelled');
        this.source = this.context.createMediaStreamSource(stream);
        this.analyser = this.context.createAnalyser(); this.analyser.fftSize = 8192;
        this.source.connect(this.analyser); // Deliberately no connection to speakers.
        const data = new Float32Array(this.analyser.fftSize);
        const fastAnalyser=this.fast?this.context.createAnalyser():null;
        if(fastAnalyser){fastAnalyser.fftSize=2048;this.source.connect(fastAnalyser);}
        const quick=fastAnalyser?new Float32Array(2048):null;this.onsets=new OnsetDetector();
        this.timer = setInterval(() => {
          if (!this.ready) return;
          this.analyser.getFloatTimeDomainData(data);
          const frame = {...detectPitch(data, this.context.sampleRate), t: this.clock()};
          if(fastAnalyser){
            fastAnalyser.getFloatTimeDomainData(quick);frame.onsets=[];let total=0;
            for(let i=0;i<quick.length;i+=256){
              let sum=0;for(let j=i;j<i+256;++j)sum+=quick[j]*quick[j];
              total+=sum;const rms=Math.sqrt(sum/256),t=frame.t-(quick.length-i)/this.context.sampleRate*1000;
              const onset=this.onsets.push(rms,t);if(onset)frame.onsets.push(onset);
            }
            frame.fastRms=Math.sqrt(total/quick.length);frame.windowMs=quick.length/this.context.sampleRate*1000;
          }
          this.frames.push(frame); if (this.frames.length > 200) this.frames.shift();
          this.frame(frame);
        }, this.fast?20:70);
        stream.getAudioTracks().forEach(track => { track.onended = () => this.lost('Microphone disconnected or permission removed'); });
      } catch (e) { await this.close(false); throw e; }
    }
    async devices() {
      if (!root.navigator?.mediaDevices?.enumerateDevices) return [];
      return (await root.navigator.mediaDevices.enumerateDevices()).filter(d => d.kind === 'audioinput');
    }
    async collect(ms, signal) {
      check(signal); if (!this.ready) throw new Error('Enable the microphone before testing');
      const start = this.clock(); await sleep(ms, signal);
      if (!this.ready) throw new Error('Microphone is no longer running');
      return this.frames.filter(f => f.t > start);
    }
    async close(cancelPending = true) {
      if (cancelPending) ++this.generation;
      clearInterval(this.timer); this.timer = null;
      this.source?.disconnect(); this.source = this.analyser = null;
      if (this.stream) this.stream.getTracks().forEach(t => { t.onended = null; t.stop(); });
      this.stream = null;
      const context = this.context; this.context = null;
      if (context && context.state !== 'closed') await context.close();
      this.frames = [];
    }
  }

  class Runner {
    constructor(options) {
      this.send = options.send; this.getState = options.getState; this.getConfig = options.getConfig;
      this.getFrets = options.getFrets; this.connected = options.connected;
      this.mic = options.mic; this.update = options.update || (() => {});
      this.clock = options.clock || (() => performance.now()); this.delay = options.delay || sleep;
      this.pending = null; this.running = false; this.results = []; this.stateSequence = 0;
      this.current = null; this.phase = ''; this.runStart = 0; this.report = null;
      this.waiting = false; this.continueAction = null;
    }
    notify(message) { this.message = message; this.update(this); }
    onLine(line) {
      if (line.startsWith('S ')) {
        this.stateSequence++;
        let s;
        try { s = JSON.parse(line.slice(2)); } catch { return; }
        if (this.running && this.current) {
          const valid = Boolean(s.enc && s.encValid && finite(s.encErr) && finite(s.cmdDeg) && finite(s.measuredDeg));
          const sample = {ms: Math.round(this.clock() - this.runStart), phase: this.phase,
            commandedDeg: valid ? s.cmdDeg : null, measuredDeg: valid ? s.measuredDeg : null, errorDeg: valid ? s.encErr : null};
          if (this.current.encoderTrace.length < 5000) this.current.encoderTrace.push(sample);
          if (valid && this.phase === 'press') {
            const prior = this.current.peakPressError;
            if (prior === null || Math.abs(s.encErr) > Math.abs(prior)) this.current.peakPressError = s.encErr;
          }
          if (valid && (this.phase === 'hold' || this.phase === 'listen')) this.current.heldErrors.push(s.encErr);
          if (!valid) this.current.encoderUnavailable = true;
        }
      }
      if (this.running && line === 'READY') { this.cancel('ESP32 restarted during the test'); return; }
      const pending = this.pending;
      if (!pending) return;
      if (line.startsWith('ERR ')) pending.reject(new Error(line.slice(4)));
      else if (pending.match(line)) pending.resolve(line);
    }
    async request(command, match, signal, timeout = 4000) {
      check(signal);
      if (this.pending) throw new Error('A test command is already waiting for its reply');
      let settle;
      const reply = new Promise((resolve, reject) => {
        const finish = (fn, value) => {
          if (this.pending !== settle) return;
          clearTimeout(timer); signal?.removeEventListener('abort', stop); this.pending = null; fn(value);
        };
        const stop = () => finish(reject, abortError(signal.reason?.message || signal.reason || 'Stopped'));
        const timer = setTimeout(() => finish(reject, new Error('No reply to ' + command + '. Check USB.')), timeout);
        settle = {match, resolve: v => finish(resolve, v), reject: e => finish(reject, e)};
        this.pending = settle; signal?.addEventListener('abort', stop, {once: true});
      });
      // Attach a rejection observer before awaiting the USB write (which may itself fail).
      reply.catch(() => {});
      // A stalled writer must not prevent the reply timeout or cancellation from working.
      Promise.resolve().then(() => this.send(command)).then(sent => {
        if (sent === false) settle.reject(new Error('USB write failed'));
      }, error => settle.reject(error));
      return reply;
    }
    async freshState(signal) {
      await this.request('STATE', line => line.startsWith('S '), signal);
      check(signal);
      const s = this.getState();
      if (!s) throw new Error('No valid board state');
      return s;
    }
    assertState(s) {
      if (!s.homed || !s.neu || s.homing || s.song || !s.en?.[0] || !s.en?.[1] || !s.en?.[2])
        throw new Error('Home, Set Neutral, and all three motors must stay on; stop song playback first');
    }
    async waitIdle(match, signal, timeout) {
      const end = this.clock() + timeout;
      while (this.clock() < end) {
        check(signal); const s = await this.freshState(signal); this.assertState(s);
        if (!s.busy) {
          if (!match(s)) throw new Error('Move finished at a different position or depth; test stopped');
          return s;
        }
        await this.delay(80, signal);
      }
      throw new Error('Movement timed out; test stopped');
    }
    movementTimeout(mm, depth) {
      const s = this.getState(), P = this.getConfig;
      const slide = Math.abs(mm - (s?.mm || 0)), diameter = P('spoolMm');
      const ropeDeg = slide * 360 / (Math.PI * diameter) * (finite(P('ropeFollowPct')) ? P('ropeFollowPct') / 100 : 1);
      const trims = this.getFrets().map(r => Number.parseFloat(r[3])).filter(finite);
      const extra = trims.reduce((sum, value) => sum + Math.abs(value) * 2, 0);
      const press = ropeDeg + Math.abs(depth) + Math.abs(s?.off || 0) + extra;
      const speedS = P('slideSpeed'), speedP = P('pressSpeed');
      if (!(diameter > 0 && speedS > 0 && speedP > 0)) throw new Error('Load valid motion settings before testing');
      const time = 1.875 * (slide / speedS + press / speedP) +
        Math.sqrt(5.773503 * slide / (P('slideAccel') || 1000)) + Math.sqrt(5.773503 * press / (P('pressAccel') || 3600)) + 2;
      if (time > 1800) throw new Error('These motion settings need over 30 minutes for one move; choose usable test speeds first');
      return Math.max(8000, time * 4000 + 5000);
    }
    async heldWait(ms, signal) {
      // Poll while listening too: encoder errors are diagnostic samples, not contact decisions.
      const end = this.clock() + ms;
      while (this.clock() < end) {
        const s = await this.freshState(signal); this.assertState(s);
        if (s.busy) throw new Error('Unexpected movement while listening; test stopped');
        await this.delay(Math.min(80, Math.max(1, end - this.clock())), signal);
      }
    }
    async listen(expected, options, signal) {
      this.phase = 'hold';
      const [background] = await Promise.all([this.mic.collect(280, signal), this.heldWait(280, signal)]);
      const noise = percentile(background.map(f => f.rms), 0.9);
      await this.request(options.fullSpeed ? 'PLUCK FAST' : 'PLUCK', line => line === 'OK pluck', signal);
      // Let the servo finish and replace pre-pluck analyser data before estimating pitch.
      const swing = Math.abs(this.getConfig('pickPos2') - this.getConfig('pickPos1'));
      const pickSeconds = options.fullSpeed ? swing * MG996R_SECONDS_PER_DEGREE + 0.04 : swing / this.getConfig('pickSpeed');
      await this.heldWait(Math.max(220, pickSeconds * 1000 + 200), signal);
      this.phase = 'listen';
      const [recording] = await Promise.all([this.mic.collect(options.listenMs, signal), this.heldWait(options.listenMs, signal)]);
      return assess(recording, expected, {noise, tolerance: options.tolerance});
    }
    makeRow(fret, depth, expected) {
      const row = {fret, depth, expectedHz: expected, expectedNote: expected ? noteName(expected) : null,
        audio: null, baselineError: null, peakPressError: null, heldErrors: [], heldError: null,
        encoderTrace: [], encoderUnavailable: false, encoderStatus: 'Not sampled'};
      this.results.push(row); this.current = row; return row;
    }
    finishRow(row, warning) {
      row.heldError = median(row.heldErrors);
      const errors = [row.peakPressError, row.heldError].filter(finite);
      row.encoderStatus = !errors.length ? 'Unavailable' : errors.some(e => Math.abs(e) >= warning) ? 'Difference observed' : 'Within warning level';
      if (row.encoderUnavailable) row.encoderStatus += ' (some samples unavailable)';
      this.notify('Fret ' + row.fret + ': ' + row.audio.status);
    }
    advance() {
      if (!this.waiting || !this.continueAction) return false;
      this.continueAction(); return true;
    }
    waitForContinue(nextFret, signal) {
      check(signal);
      return new Promise((resolve, reject) => {
        const cleanup = () => { this.waiting = false; this.continueAction = null; signal.removeEventListener('abort', stop); };
        const stop = () => { cleanup(); reject(abortError(signal.reason?.message || signal.reason || 'Stopped')); };
        this.continueAction = () => { cleanup(); resolve(); this.update(this); };
        signal.addEventListener('abort', stop, {once: true});
        this.waiting = true; this.nextFret = nextFret;
        this.notify('Result ready. Press Continue to test fret ' + nextFret + '.');
      });
    }
    async release(signal) {
      this.phase = 'release';
      const s = this.getState();
      await this.request('PRESS 0', line => line.startsWith('OK finger to '), signal);
      await this.waitIdle(s => Math.abs(s.off) < 0.6, signal, this.movementTimeout(s.mm, s.off));
    }
    cancel(reason = 'Stopped', sendStop = true) {
      if (!this.running) return;
      this.abort.abort(abortError(reason));
      this.message = reason;
      if (sendStop) Promise.resolve().then(() => this.send('STOP')).catch(() => {});
    }
    async run(options) {
      if (options.guided) options = {...options, fret: 'all', reference: 'manual', openHz: E4_HZ, fullSpeed: true};
      if (this.running) throw new Error('A fret test is already running');
      if (!this.connected()) throw new Error('Connect USB first');
      if (!this.mic.ready) throw new Error('Enable the microphone first');
      if (!(options.tolerance >= 1 && options.tolerance <= 100 && options.listenMs >= 500 && options.listenMs <= 5000 &&
        options.encoderWarning >= 0.1 && options.encoderWarning <= 90)) throw new Error('Check the test settings');
      if (options.reference === 'manual' && !(options.openHz >= 45 && options.openHz <= 1000)) throw new Error('Open-string frequency must be 45 to 1000 Hz');
      this.running = true; this.abort = new AbortController(); const signal = this.abort.signal;
      this.results = []; this.runStart = this.clock(); this.current = null; this.waiting = false;
      this.report = {version: 2, startedAt: new Date().toISOString(), options: {...options}, referenceHz: options.guided ? E4_HZ : null, scaleMm: SCALE_MM,
        encoderSampleIntervalMs: 80, savedValuesChanged: false, completed: false, rows: this.results};
      this.notify('Checking USB, saved fret values, and microphone…');
      let normal = false;
      try {
        await this.request('PING', line => line === 'OK pong', signal);
        await this.request('CFG', line => line === 'CEND', signal);
        await this.request('FRETS', line => line === 'FEND', signal);
        const s = await this.freshState(signal); this.assertState(s);
        if (s.busy) throw new Error('Wait for movement to finish before starting the test');
        if (options.fullSpeed && !finite(this.getConfig('pickFast'))) throw new Error('Upload the updated guitar_robot sketch once to enable maximum-speed MG996R plucking');
        const byNumber = new Map(this.getFrets().map(r => [Number(r[0]), r]));
        const frets = [...byNumber.values()].filter(r => finite(Number.parseFloat(r[1])) && (options.fret === 'all' || Number(r[0]) === Number(options.fret)))
          .map(r => ({n: Number(r[0]), mm: Number.parseFloat(r[1]), depth: finite(Number.parseFloat(r[2])) ? Number.parseFloat(r[2]) : this.getConfig('pressDeg')}))
          .sort((a,b) => a.n - b.n);
        if (!frets.length) throw new Error('No saved fret positions selected');
        if (options.guided) {
          const missing = Array.from({length: 12}, (_,i) => i + 1).filter(n => !frets.some(f => f.n === n));
          if (missing.length) throw new Error('Save the positions for frets ' + missing.join(', ') + ' before starting');
        }
        if (frets.some(f => !(f.n >= 1 && f.n <= 12 && f.mm >= 0 && f.mm <= this.getConfig('maxTravelMm') && finite(f.depth) && Math.abs(f.depth) <= 3600)))
          throw new Error('A selected fret is beyond the travel limit or has an invalid depth');
        this.report.savedFrets = frets.map(f => ({...f}));
        let openHz = options.openHz;
        if (!options.guided) {
          await this.release(signal);
          await this.delay(450, signal);
          await this.waitIdle(s => Math.abs(s.off) < 0.6, signal, this.movementTimeout(s.mm, 0));
          const reference = this.makeRow(0, 0, options.reference === 'manual' ? options.openHz : null);
          this.notify('Plucking and measuring the open string…');
          reference.audio = await this.listen(reference.expectedHz, options, signal);
          this.finishRow(reference, options.encoderWarning);
          if (options.reference !== 'manual' && reference.audio.status !== 'REFERENCE')
            throw new Error('No stable open-string reference. Move the microphone closer, reduce noise, and try again');
          openHz = options.reference === 'manual' ? options.openHz : reference.audio.hz;
          if (options.reference !== 'manual') { reference.expectedHz = openHz; reference.expectedNote = noteName(openHz); }
          this.current = null;
        }
        this.report.referenceHz = openHz;
        for (const [index, fret] of frets.entries()) {
          check(signal);
          this.notify('Fret ' + fret.n + ': lifting and moving to its saved position…');
          this.phase = 'move';
          await this.request('FRET ' + fret.n, line => line.startsWith('OK going to '), signal);
          await this.waitIdle(s => Math.abs(s.mm - fret.mm) <= 0.55 && Math.abs(s.off) < 0.6, signal, this.movementTimeout(fret.mm, 0));
          // Let ordinary released-position correction settle before recording a load baseline.
          await this.delay(450, signal);
          const base = await this.waitIdle(s => Math.abs(s.off) < 0.6, signal, this.movementTimeout(fret.mm, 0));
          const row = this.makeRow(fret.n, fret.depth, openHz * 2 ** (fret.n / 12));
          row.theoreticalNutMm = expectedFret(fret.n).nutMm;
          row.baselineError = base.enc && base.encValid && finite(base.encErr) ? base.encErr : null;
          this.phase = 'press'; this.notify('Fret ' + fret.n + ': pressing to saved depth ' + fret.depth.toFixed(1) + '°…');
          await this.request('PRESSTO ' + fret.depth.toFixed(1), line => line.startsWith('OK finger to '), signal);
          await this.waitIdle(s => Math.abs(s.off - fret.depth) < 0.6 && Math.abs(s.mm - fret.mm) <= 0.55, signal, this.movementTimeout(fret.mm, fret.depth));
          this.phase = 'hold'; await this.heldWait(Math.max(80, this.getConfig('settleMs') || 0), signal);
          this.notify('Fret ' + fret.n + ': plucking and listening…');
          row.audio = await this.listen(row.expectedHz, options, signal);
          this.finishRow(row, options.encoderWarning); this.current = null;
          if (options.guided) {
            this.notify('Fret ' + fret.n + ' result ready; releasing the string…');
            await this.release(signal);
            if (index + 1 < frets.length) await this.waitForContinue(frets[index + 1].n, signal);
          }
        }
        if (!options.guided) { this.notify('Test finished; releasing the string…'); await this.release(signal); }
        normal = this.report.completed = true;
        const passed = this.results.filter(r => r.fret && r.audio?.status === 'PASS').length;
        this.message = 'Finished: ' + passed + ' of ' + frets.length + ' frets passed pitch. Saved values unchanged.';
      } catch (e) {
        this.report.error = e.message;
        this.abort.abort(e);
        if (e.name !== 'AbortError') Promise.resolve().then(() => this.send('STOP')).catch(() => {});
        this.message = (e.name === 'AbortError' ? 'Stopped: ' : 'Test stopped: ') + e.message + '. Saved values unchanged.';
      } finally {
        this.current = null; this.phase = ''; this.running = false; this.waiting = false; this.continueAction = null;
        this.report.finishedAt = new Date().toISOString(); this.report.completed = normal;
        this.update(this);
      }
      return this.report;
    }
  }

  function csv(report) {
    const quote = value => '"' + String(value ?? '').replaceAll('"', '""') + '"';
    const rows = [['Fret','Saved depth deg','Expected note','Expected Hz','Heard note','Heard Hz','Difference Hz','Cents','Pitch result',
      'Encoder before press deg','Peak sampled press error deg','Median held error deg','Encoder result','Reference Hz','Run completed']];
    for (const r of report.rows) rows.push([r.fret,r.depth,r.expectedNote,r.expectedHz,r.audio?.note,r.audio?.hz,r.audio?.differenceHz,r.audio?.cents,r.audio?.status || 'Incomplete',
      r.baselineError,r.peakPressError,r.heldError,r.encoderStatus,report.referenceHz,report.completed]);
    return rows.map(row => row.map(quote).join(',')).join('\r\n');
  }

  function attach(options) {
    const $ = options.$;
    let busyMic = false, startGeneration = 0;
    const mic = new Microphone({
      onFrame: f => { $('ftMicLive').textContent = f.clip > 0.01 ? 'Microphone is clipping: lower input gain or move it farther away.' :
        f.hz ? noteName(f.hz) + ' · ' + f.hz.toFixed(1) + ' Hz' : 'Listening — no clear pitch'; },
      onLost: message => {
        runner.cancel(message); mic.close().catch(() => {});
        $('ftMic').textContent = 'Enable microphone'; $('ftMicLive').textContent = message;
      }
    });
    const display = value => finite(value) ? value.toFixed(2) + '°' : '—';
    function render(runner) {
      $('ftStatus').textContent = runner.message || 'Connect USB, Home and Set Neutral first. Start tests fret 1.';
      $('ftStart').disabled = runner.running || busyMic;
      $('ftContinue').disabled = !runner.waiting;
      $('ftContinue').textContent = runner.waiting ? 'Continue → fret ' + runner.nextFret : 'Continue';
      $('ftStop').disabled = !runner.running && !busyMic;
      $('ftMic').disabled = busyMic || runner.running;
      $('ftDevice').disabled = busyMic || runner.running;
      for (const id of ['ftTolerance','ftListen','ftEncoderWarning']) $(id).disabled = runner.running || busyMic;
      $('ftCsv').disabled = $('ftJson').disabled = !runner.results.length;
      const body = $('ftRows'), enc = $('ftEncoderRows'); body.textContent = ''; enc.textContent = '';
      const signed = (value, unit = '') => finite(value) ? (value > 0 ? '+' : '') + value.toFixed(2) + unit : '—';
      for (const row of runner.results) {
        const tr = document.createElement('tr'), audio = row.audio;
        const values = [row.fret, row.expectedNote, row.expectedHz?.toFixed(2) || '—',
          audio?.hz ? audio.hz.toFixed(2) : '—', signed(audio?.differenceHz), signed(audio?.cents),
          audio?.status || (runner.running ? 'Testing…' : 'Incomplete')];
        for (const value of values) { const td = document.createElement('td'); td.textContent = String(value); tr.appendChild(td); }
        if (audio?.status === 'PASS' || audio?.status === 'REFERENCE') tr.className = 'ft-pass';
        else if (audio) tr.className = 'ft-fail';
        body.appendChild(tr);
        const er = document.createElement('tr');
        for (const value of [row.fret, display(row.peakPressError), display(row.heldError), row.encoderStatus]) {
          const td = document.createElement('td'); td.textContent = String(value); er.appendChild(td);
        }
        enc.appendChild(er);
      }
      const last = runner.results.at(-1);
      $('ftCurrent').hidden = !last;
      if (last) {
        const audio = last.audio;
        $('ftCurrentTitle').textContent = 'Fret ' + last.fret + ' · ' + last.expectedNote;
        $('ftExpected').textContent = last.expectedHz.toFixed(2) + ' Hz';
        $('ftHeard').textContent = audio?.hz ? audio.hz.toFixed(2) + ' Hz' : '—';
        $('ftDifference').textContent = signed(audio?.differenceHz, ' Hz') + ' · ' + signed(audio?.cents, ' cents');
        $('ftVerdict').textContent = audio?.status || (runner.running ? 'Listening…' : 'Incomplete');
        $('ftCurrent').className = 'ft-current ' + (audio?.status === 'PASS' ? 'ft-current-pass' : audio ? 'ft-current-fail' : '');
        $('ftDepthLine').textContent = 'Saved press depth: ' + last.depth.toFixed(1) + '°. Theoretical fret position: ' + expectedFret(last.fret).nutMm.toFixed(2) + ' mm from the nut.';
      }
    }
    const runner = new Runner({...options, mic, update: render});
    function refreshFrets() {
      const rows = new Map(options.getFrets().map(r => [Number(r[0]),r]));
      const valid = [...rows.values()].filter(r => Number(r[0]) >= 1 && Number(r[0]) <= 12 && finite(Number.parseFloat(r[1])));
      const depths = valid.filter(r => finite(Number.parseFloat(r[2]))).length;
      $('ftSavedCount').textContent = valid.length + '/12 fret positions saved · ' + depths + '/12 press depths saved';
    }
    async function enableMic() {
      if (runner.running || busyMic) return false;
      busyMic = true; render(runner); $('ftMicLive').textContent = 'Waiting for microphone permission…';
      try {
        const selected = $('ftDevice').value;
        await mic.enable(selected); const devices = await mic.devices();
        const active = mic.stream.getAudioTracks()[0]?.getSettings?.().deviceId || selected;
        $('ftDevice').textContent = ''; $('ftDevice').add(new Option('System default microphone', ''));
        devices.forEach((d, i) => $('ftDevice').add(new Option(d.label || 'Microphone ' + (i + 1), d.deviceId)));
        if (active) $('ftDevice').value = active;
        $('ftMic').textContent = 'Microphone on'; $('ftMicLive').textContent = 'Microphone enabled. Keep other sounds quiet.';
        return true;
      } catch (e) { $('ftMicLive').textContent = 'Microphone: ' + e.message; return false; }
      finally { busyMic = false; render(runner); }
    }
    $('ftMic').onclick = enableMic;
    $('ftDevice').onchange = enableMic;
    $('ftStart').onclick = async () => {
      if (runner.running || busyMic) return;
      const generation = ++startGeneration;
      try {
        if (!options.connected()) throw new Error('Connect USB first');
        if(options.blocked?.())throw new Error('Stop playback listening before starting a fret test');
        if (!mic.ready && !await enableMic()) return;
        if (generation !== startGeneration) return;
        await runner.run({guided: true, tolerance: Number($('ftTolerance').value),
          listenMs: Number($('ftListen').value) * 1000, encoderWarning: Number($('ftEncoderWarning').value)});
      }
      catch (e) { runner.notify(e.message); }
    };
    $('ftContinue').onclick = () => runner.advance();
    $('ftStop').onclick = () => {
      ++startGeneration; runner.cancel('Stop pressed');
      if (busyMic) mic.close().catch(() => {});
    };
    $('ftMicOff').onclick = async () => { ++startGeneration; runner.cancel('Microphone switched off'); await mic.close(); $('ftMic').textContent = 'Enable microphone'; $('ftMicLive').textContent = 'Microphone off'; };
    function download(extension, data, type) {
      if (!runner.report) return;
      const url = URL.createObjectURL(new Blob([data], {type})), a = document.createElement('a');
      a.href = url; a.download = 'guitar-fret-test-' + new Date().toISOString().replaceAll(':', '-') + '.' + extension;
      a.click(); setTimeout(() => URL.revokeObjectURL(url), 1000);
    }
    $('ftCsv').onclick = () => download('csv', csv(runner.report), 'text/csv;charset=utf-8');
    $('ftJson').onclick = () => download('json', JSON.stringify(runner.report, null, 2), 'application/json');
    refreshFrets(); render(runner);
    return {get running() { return runner.running || busyMic; }, runner,
      cancel(message, sendStop) {
        ++startGeneration; runner.cancel(message, sendStop);
        if (busyMic) mic.close().catch(() => {});
      },
      onLine(line) { runner.onLine(line); if (line === 'FEND') refreshFrets(); },
      async close() { ++startGeneration; runner.cancel('Page closed'); await mic.close(); }
    };
  }

  const api = {E4_HZ, SCALE_MM, expectedFret, detectPitch, assess, cents, noteName, median, OnsetDetector, Microphone, Runner, csv, attach};
  root.GuitarFretTest = api;
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
})(globalThis);
