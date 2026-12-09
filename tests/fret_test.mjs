import assert from 'node:assert/strict';
import {createRequire} from 'node:module';
const require=createRequire(import.meta.url);
const {E4_HZ,SCALE_MM,expectedFret,detectPitch,assess,cents,noteName,Runner,Microphone,csv}=require('../web/fret_test.js');
let seed=173;
function random(){seed=(1664525*seed+1013904223)>>>0;return seed/4294967296-.5;}
function waveform(hz,rate,kind='guitar'){
  return Float32Array.from({length:8192},(_,i)=>{
    const t=i/rate, angle=2*Math.PI*hz*t;
    if(kind==='sine') return .3*Math.sin(angle);
    return Math.exp(-t*.7)*(.1*Math.sin(angle+.3)+.35*Math.sin(2*angle)+.12*Math.sin(3*angle-.2))+.008*random();
  });
}
let pitchCases=0;
for(const rate of [44100,48000,96000]){
  for(const open of [82.4069,146.8324,196,329.6276]){
    for(let fret=0;fret<=12;fret++){
      const hz=open*2**(fret/12), r=detectPitch(waveform(hz,rate),rate);
      assert.ok(r.hz,`no pitch at ${hz}, ${rate}`);
      assert.ok(Math.abs(cents(r.hz,hz))<8,`${hz}, ${rate}: detected ${r.hz}`);
      assert.ok(r.confidence>.85);pitchCases++;
    }
  }
}
assert.equal(noteName(196),'G3');assert.equal(noteName(392),'G4');
assert.ok(Math.abs(E4_HZ-329.6275569)<1e-6);assert.equal(SCALE_MM,647.7);
assert.ok(Math.abs(expectedFret(1).hz-349.2282314)<1e-6);assert.ok(Math.abs(expectedFret(12).hz-659.2551138)<1e-6);
assert.equal(expectedFret(12).nutMm,323.85);assert.equal(noteName(expectedFret(1).hz),'F4');assert.equal(noteName(expectedFret(12).hz),'E5');
assert.equal(detectPitch(new Float32Array(8192),48000).hz,null);
assert.equal(detectPitch(Float32Array.from({length:8192},()=>random()*.1),48000).hz,null);
const makeFrames=(hz,rms=.1)=>Array.from({length:14},(_,i)=>({hz:hz*2**(((i%3)-1)/1200),confidence:.99,rms,clip:0}));
assert.equal(assess(makeFrames(196),196).status,'PASS');
assert.equal(assess(makeFrames(196*2**(.5/12)),196).status,'SHARP');
assert.equal(assess(makeFrames(196*2**(-.5/12)),196).status,'FLAT');
assert.equal(assess(makeFrames(392),196).status,'WRONG OCTAVE');
assert.equal(assess(makeFrames(196),null).status,'REFERENCE');
assert.equal(assess(makeFrames(196,.001),196).status,'NO CLEAR NOTE');
assert.equal(assess(makeFrames(196,.01),196,{noise:.008}).status,'NO CLEAR NOTE');
assert.equal(assess(makeFrames(196).map(f=>({...f,clip:.1})),196).status,'MIC CLIPPING');
assert.equal(assess(makeFrames(196).map((f,i)=>({...f,hz:f.hz*2**((i%2?100:-100)/1200)})),196).status,'UNSTABLE');
assert.equal(assess(makeFrames(196).slice(0,4),196).status,'NO CLEAR NOTE');
console.log(`PASS pitch detection (${pitchCases} guitar-like tones) and result classification`);

const options={fret:'all',reference:'open',openHz:196,tolerance:20,listenMs:1200,encoderWarning:2};
function fixture(settings={}){
  let time=0, target=null, ticks=0;
  let state={mm:0,homed:1,sw:0,homing:0,neu:1,off:0,fret:0,enc:1,encValid:1,encErr:.2,cmdDeg:0,measuredDeg:-.2,
    busy:0,en:[1,1,1],pick:80,song:0};
  const cfg={spoolMm:17,ropeFollowPct:100,slideSpeed:100,pressSpeed:360,slideAccel:1000,pressAccel:3600,
    settleMs:80,pickPos1:80,pickPos2:100,pickSpeed:2000,pickFast:settings.oldFirmware?undefined:1,maxTravelMm:330,pressDeg:90};
  const saved=Array.from({length:12},(_,i)=>[String(i+1),String(300-i*20),String(237+(i%3)*.4),'nan']);
  if(settings.invalidFret)saved[3][1]='400';
  if(settings.missingFret)saved.splice(settings.missingFret-1,1);
  const before=JSON.stringify({saved,cfg}), sent=[], audioCache=new Map();
  let runner;
  const signalCheck=signal=>{if(signal?.aborted){const e=new Error(signal.reason?.message||'Stopped');e.name='AbortError';throw e;}};
  const mic={ready:true,async collect(ms,signal){
    signalCheck(signal);
    if(settings.onCollect)settings.onCollect(runner,ms);
    signalCheck(signal);
    if(ms<300)return makeFrames(null,.0005);
    const fret=state.off>.6?state.fret:0;
    let hz=(settings.openHz||195.5)*2**(fret/12);
    if(settings.wrongFret===fret)hz*=2**(.8/12);
    if(settings.noReference&&fret===0)return makeFrames(null,.0001);
    if(!audioCache.has(hz))audioCache.set(hz,detectPitch(waveform(hz,48000),48000));
    return Array.from({length:14},(_,i)=>({...audioCache.get(hz),t:time+i*70}));
  }};
  const emit=line=>runner.onLine(line);
  const send=async command=>{
    sent.push(command);
    queueMicrotask(()=>{
      if(settings.onSend?.(runner,command)===false)return;
      if(command==='PING')emit('OK pong');
      else if(command==='CFG')emit('CEND');
      else if(command==='FRETS')emit('FEND');
      else if(command==='STATE'){
        if(ticks>0){
          ticks--;
          if(!ticks){state={...state,...target,busy:0,encErr:target.off>.6?.7:.2};target=null;}
          else state={...state,busy:1,encErr:runner.phase==='press'?3.2:.2};
        }
        state.cmdDeg=-state.mm*360/(Math.PI*17)+state.off;state.measuredDeg=state.cmdDeg-state.encErr;
        if(settings.encoderOffline)state.encValid=0;
        if(settings.reboot&&runner.phase==='press'){emit('READY');return;}
        emit('S '+JSON.stringify(state));
        settings.onState?.(runner,state);
      } else if(command==='PRESS 0'){
        target={...state,off:0};ticks=3;state.busy=1;emit('OK finger to 0.0 deg');
      } else if(command.startsWith('FRET ')){
        const n=Number(command.split(' ')[1]);target={...state,mm:Number(saved[n-1][1]),off:0,fret:n};ticks=3;state.busy=1;emit('OK going to '+target.mm+' mm');
      } else if(command.startsWith('PRESSTO ')){
        if(settings.rejectPress){emit('ERR rejected for test');return;}
        target={...state,off:Number(command.split(' ')[1])};ticks=3;state.busy=1;emit('OK finger to '+target.off+' deg');
      } else if(command==='PLUCK'||command==='PLUCK FAST'){
        assert.equal(state.busy,0);state.pick=state.pick===80?100:80;emit('OK pluck');
      } else if(command==='STOP'){
        state.busy=0;ticks=0;target=null;emit('OK stopped');
      } else throw new Error('Unexpected command: '+command);
    });
    return true;
  };
  runner=new Runner({send,getState:()=>state,getConfig:key=>cfg[key],getFrets:()=>saved,connected:()=>true,mic,
    clock:()=>time,delay:async(ms,signal)=>{signalCheck(signal);time+=ms;settings.onDelay?.(runner,ms);signalCheck(signal);}});
  return {runner,sent,state:()=>state,unchanged:()=>assert.equal(JSON.stringify({saved,cfg}),before),mic};
}
{
  const f=fixture();const report=await f.runner.run(options);
  assert.equal(report.completed,true);assert.equal(report.rows.length,13);
  assert.ok(Math.abs(report.referenceHz-195.5)<.1);
  for(const row of report.rows.filter(r=>r.fret)){
    assert.equal(row.audio.status,'PASS');assert.equal(row.peakPressError,3.2);assert.equal(row.heldError,.7);
    assert.equal(row.encoderStatus,'Difference observed');assert.ok(row.encoderTrace.length>10);
    assert.equal(row.depth,Number(237+((row.fret-1)%3)*.4));
  }
  assert.equal(f.sent.filter(c=>c==='PLUCK').length,13);assert.equal(f.state().off,0);
  assert.ok(!f.sent.some(c=>/^(SET|FPRESS|SAVEFRET|CAP|NEUTRAL|HOME|WIND)/.test(c)));
  assert.ok(csv(report).includes('Peak sampled press error deg'));assert.equal(csv(report).split('\r\n').length,14);
  f.unchanged();
}
{
  const f=fixture({wrongFret:5});const report=await f.runner.run(options);
  assert.equal(report.rows.find(r=>r.fret===5).audio.status,'SHARP');
  assert.equal(report.completed,true);assert.equal(report.rows.filter(r=>r.audio?.status==='PASS').length,11);f.unchanged();
}
{
  const f=fixture();const report=await f.runner.run({...options,fret:'12',reference:'manual',openHz:196});
  assert.equal(report.completed,true);assert.deepEqual(report.rows.map(r=>r.fret),[0,12]);assert.equal(report.referenceHz,196);f.unchanged();
}
for(const phase of ['press','listen']){
  const f=fixture({onState(runner){if(runner.phase===phase)runner.cancel('Test cancellation');}});
  const report=await f.runner.run(options);assert.equal(report.completed,false);assert.match(report.error,/cancellation/);
  const stop=f.sent.indexOf('STOP');assert.ok(stop>=0);assert.ok(!f.sent.slice(stop+1).some(c=>/^(FRET |PRESSTO |PRESS |PLUCK)/.test(c)));f.unchanged();
}
for(const settings of [{noReference:true},{invalidFret:true},{rejectPress:true},{reboot:true}]){
  const f=fixture(settings);const report=await f.runner.run(options);assert.equal(report.completed,false);assert.ok(f.sent.includes('STOP'));f.unchanged();
}
{
  const f=fixture({encoderOffline:true});const report=await f.runner.run({...options,fret:'2'});
  assert.equal(report.completed,true);const row=report.rows[1];assert.equal(row.audio.status,'PASS');assert.match(row.encoderStatus,/Unavailable/);
  assert.equal(row.peakPressError,null);f.unchanged();
}
{
  const f=fixture();f.mic.ready=false;await assert.rejects(()=>f.runner.run(options),/Enable the microphone/);assert.equal(f.sent.length,0);
}
{
  const f=fixture({onSend(runner,command){if(command==='PRESSTO 237.0'){runner.cancel('USB disconnected',false);return false;}}});
  const report=await f.runner.run(options);assert.equal(report.completed,false);assert.match(report.error,/USB disconnected/);
}
{
  const f=fixture();const abort=new AbortController();
  f.runner.send=async()=>false;
  await assert.rejects(()=>f.runner.request('PING',()=>false,abort.signal,20),/USB write failed/);
  f.runner.send=async()=>true;
  await assert.rejects(()=>f.runner.request('PING',()=>false,abort.signal,10),/No reply/);
  f.runner.send=()=>new Promise(()=>{});
  await assert.rejects(()=>f.runner.request('PING',()=>false,abort.signal,10),/No reply/);
}
console.log('PASS fret-test sequencing, saved-value protection, encoder diagnostics, cancellation, and failure handling');

async function waitFor(predicate){
  for(let i=0;i<500;i++){if(predicate())return;await new Promise(resolve=>setImmediate(resolve));}
  throw new Error('Timed out waiting for guided-test checkpoint');
}
{
  const f=fixture({openHz:E4_HZ});const finished=f.runner.run({...options,guided:true});
  for(let fret=1;fret<=11;fret++){
    await waitFor(()=>f.runner.waiting&&f.runner.results.length===fret);
    assert.equal(f.runner.results.at(-1).fret,fret);assert.equal(f.runner.results.at(-1).audio.status,'PASS');
    assert.equal(f.state().off,0);assert.equal(f.sent.filter(c=>c==='PLUCK FAST').length,fret);
    const prior=f.sent.length;await new Promise(resolve=>setImmediate(resolve));assert.equal(f.sent.length,prior,'must wait for Continue');
    assert.equal(f.runner.advance(),true);assert.equal(f.runner.advance(),false,'double click must not skip a fret');
  }
  const report=await finished;assert.equal(report.completed,true);assert.equal(report.rows.length,12);
  assert.deepEqual(report.rows.map(r=>r.fret),Array.from({length:12},(_,i)=>i+1));
  assert.equal(report.rows[0].expectedNote,'F4');assert.equal(report.rows[11].expectedNote,'E5');
  assert.equal(report.referenceHz,E4_HZ);assert.equal(report.scaleMm,647.7);assert.equal(f.sent.filter(c=>c==='PLUCK FAST').length,12);
  assert.ok(!f.sent.includes('PLUCK'));assert.ok(report.rows.every(r=>r.audio.status==='PASS'&&Number.isFinite(r.audio.differenceHz)));
  assert.equal(f.state().off,0);f.unchanged();
}
{
  const f=fixture({openHz:E4_HZ});const finished=f.runner.run({...options,guided:true});
  await waitFor(()=>f.runner.waiting);f.runner.cancel('Stopped while reviewing result');
  const report=await finished;assert.equal(report.completed,false);assert.equal(report.rows.length,1);
  assert.match(report.error,/reviewing/);assert.equal(f.runner.advance(),false);assert.equal(f.sent.filter(c=>c.startsWith('FRET ')).length,1);f.unchanged();
}
for(const setup of [{oldFirmware:true},{missingFret:1}]){
  const f=fixture(setup);const report=await f.runner.run({...options,guided:true});
  assert.equal(report.completed,false);assert.equal(f.sent.filter(c=>/^(FRET |PRESSTO |PRESS |PLUCK)/.test(c)).length,0);f.unchanged();
}
console.log('PASS fixed E4 targets, one-fret Start/Continue sequencing, no automatic advance, paused Stop, and firmware compatibility checks');

// Exercise permission and cleanup paths without requesting a real microphone.
const navigatorDescriptor=Object.getOwnPropertyDescriptor(globalThis,'navigator');
const savedAudio=globalThis.AudioContext;
try{
  let constraints,connectedTo,contextClosed=false,stopped=false;
  const track={readyState:'live',onended:null,stop(){stopped=true;this.readyState='ended';},getSettings(){return{deviceId:'fake-mic'};}};
  const stream={getAudioTracks:()=>[track],getTracks:()=>[track]};
  globalThis.AudioContext=class{
    constructor(){this.state='running';this.sampleRate=48000;}
    async resume(){}
    createMediaStreamSource(){return{connect(target){connectedTo=target;},disconnect(){}};}
    createAnalyser(){return{fftSize:8192,getFloatTimeDomainData(data){data.set(waveform(196,48000));}};}
    async close(){contextClosed=true;this.state='closed';}
  };
  Object.defineProperty(globalThis,'navigator',{configurable:true,value:{mediaDevices:{
    async getUserMedia(c){constraints=c;return stream;},async enumerateDevices(){return[{kind:'audioinput',deviceId:'fake-mic',label:'Fake'}];}
  }}});
  const mic=new Microphone();await mic.enable('fake-mic');assert.equal(mic.ready,true);
  assert.deepEqual(constraints.audio.deviceId,{exact:'fake-mic'});assert.equal(constraints.audio.echoCancellation,false);assert.equal(constraints.video,false);
  assert.ok(connectedTo);assert.equal((await mic.devices()).length,1);
  assert.ok((await mic.collect(300,new AbortController().signal)).length>=3);
  await mic.close();assert.equal(mic.ready,false);assert.ok(stopped&&contextClosed);
  const workingContext=globalThis.AudioContext;track.readyState='live';
  globalThis.AudioContext=class extends workingContext{constructor(){super();this.state='suspended';}resume(){return new Promise(()=>{});}};
  const suspended=new Microphone({startTimeoutMs:10});await assert.rejects(()=>suspended.enable(),/Audio input did not start/);assert.equal(suspended.ready,false);
  globalThis.AudioContext=workingContext;
  navigator.mediaDevices.getUserMedia=async()=>{throw new Error('Permission denied');};
  await assert.rejects(()=>mic.enable(),/Permission denied/);assert.equal(mic.ready,false);
  let grant;stopped=false;track.readyState='live';navigator.mediaDevices.getUserMedia=()=>new Promise(resolve=>{grant=resolve;});
  const pending=mic.enable();await Promise.resolve();await Promise.resolve();await mic.close();grant(stream);
  await assert.rejects(()=>pending,/cancelled/);assert.equal(stopped,true);assert.equal(mic.ready,false);
}finally{
  if(navigatorDescriptor)Object.defineProperty(globalThis,'navigator',navigatorDescriptor);else delete globalThis.navigator;
  if(savedAudio)globalThis.AudioContext=savedAudio;else delete globalThis.AudioContext;
}
console.log('PASS microphone permissions, source setup, sampling, shutdown, and pending-permission cancellation');
