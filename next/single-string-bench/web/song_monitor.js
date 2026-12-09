// Playback telemetry + local microphone onset estimates. Never edits calibration.
(function(root){
  'use strict';
  const api=root.GuitarFretTest||(typeof require==='function'?require('./fret_test.js'):null);
  const {Runner,Microphone,median}=api;
  const finite=Number.isFinite;
  const boardDelta=(value,base)=>(Number(value)-Number(base))|0;
  const quote=value=>'"'+String(value??'').replaceAll('"','""')+'"';
  function alignOnsets(notes,onsets,lag){
    let cursor=0,error=0;const matches=[];
    for(let i=0;i<notes.length;i++){
      const command=notes[i].commandHostMs,predicted=command+lag;
      const interval=i+1<notes.length?notes[i+1].commandHostMs-command:i?command-notes[i-1].commandHostMs:500;
      const width=Math.min(250,Math.max(40,interval*.4));
      const lower=Math.max(command-10,predicted-width),upper=Math.min(command+800,predicted+width);
      while(cursor<onsets.length&&onsets[cursor].t<lower)++cursor;
      let chosen=-1,distance=Infinity;
      for(let j=cursor;j<onsets.length&&onsets[j].t<=upper;j++){
        const d=Math.abs(onsets[j].t-predicted);if(d<distance){chosen=j;distance=d;}
      }
      matches.push(chosen<0?null:onsets[chosen]);
      if(chosen>=0){cursor=chosen+1;error+=distance;}
    }
    return {matches,count:matches.filter(Boolean).length,error,first:!!matches[0]};
  }
  function analyse(report){
    const notes=report.notes,onsets=[...report.onsets].sort((a,b)=>a.t-b.t);
    if(!report.sync)return report;
    const host=ms=>report.sync.hostMs+boardDelta(ms,report.sync.boardMs);
    for(const n of notes){n.commandHostMs=host(n.actualMs);n.scheduledHostMs=host(n.scheduledMs);}
    // Estimate a common input/servo lag from the whole sequence, rather than assuming
    // that every sound must arrive before the next command (false for rapid notes).
    const candidates=new Set([0]);
    for(const n of notes.slice(0,8))for(const o of onsets){
      const lag=o.t-n.commandHostMs;if(lag>=-10&&lag<=800)candidates.add(Math.round(lag/5)*5);if(lag>800)break;
    }
    let best=null;
    for(const lag of candidates){
      const alignment=alignOnsets(notes,onsets,lag);
      if(!best||alignment.count>best.count||(alignment.count===best.count&&(alignment.error<best.error-.001||(Math.abs(alignment.error-best.error)<=.001&&alignment.first&&!best.first))))best=alignment;
    }
    let baseline=median(best.matches.flatMap((o,i)=>o?[o.t-notes[i].commandHostMs]:[]));
    if(baseline!==null)best=alignOnsets(notes,onsets,baseline);
    baseline=median(best.matches.flatMap((o,i)=>o?[o.t-notes[i].commandHostMs]:[]));
    report.baselineAcousticDelayMs=baseline;
    for(let i=0;i<notes.length;i++){
      const n=notes[i],onset=best.matches[i];
      n.onsetHostMs=null;n.acousticDelayMs=null;n.extraAcousticDelayMs=null;
      if(onset){n.onsetHostMs=onset.t;n.acousticDelayMs=n.onsetHostMs-n.commandHostMs;n.extraAcousticDelayMs=n.acousticDelayMs-(baseline??0);}
      const ready=report.events.filter(e=>e.type==='phase'&&e.index===n.index&&e.phase==='ready').at(-1);
      n.preparationMarginMs=ready?boardDelta(n.scheduledMs,ready.boardMs):null;
      n.result=n.firmwareLateMs>5?'BOARD LATE':n.onsetHostMs===null?'NO CLEAR ONSET':Math.abs(n.extraAcousticDelayMs)>50?'SOUND TIMING VARIED':'ON TIME';
      if(n.result==='ON TIME'&&n.extraGapMs>2)n.result='ON PLAN · ADDED GAP';
    }
    report.summary={notes:notes.length,matched:notes.filter(n=>n.onsetHostMs!==null).length,
      maxBoardLateMs:Math.max(0,...notes.map(n=>n.firmwareLateMs)),
      maxExtraAcousticMs:Math.max(0,...notes.filter(n=>finite(n.extraAcousticDelayMs)).map(n=>Math.abs(n.extraAcousticDelayMs))),
      maxEncoderErrorDeg:Math.max(0,...notes.map(n=>n.encoderPeak||0),...report.encoder.map(e=>Math.abs(e.errorDeg||0)),...report.events.filter(e=>e.type==='encoder alert').map(e=>Math.abs(e.errorDeg||0)),Math.abs(report.encoderFault?.errorDeg||0))};
    return report;
  }
  function csv(report){
    const rows=[['Note','Fret','Score spacing ms','Performed spacing ms','Planned gap after ms','Hold target ms','Scheduled board ms','Actual pluck-command board ms','Firmware late ms','Preparation margin ms',
      'Sound onset host ms (estimated)','Command-to-sound ms (includes input/servo latency)','Extra sound delay vs median ms',
      'Encoder peak deg','Result','Requested BPM','Effective BPM','Clock uncertainty +/-ms']];
    for(const n of report.notes)rows.push([n.index+1,n.fret,n.scoreSpacingMs,n.performedSpacingMs,n.extraGapMs,n.holdTargetMs,n.scheduledMs,n.actualMs,n.firmwareLateMs,n.preparationMarginMs,n.onsetHostMs,n.acousticDelayMs,n.extraAcousticDelayMs,n.encoderPeak,n.result,report.plan?.requested,report.plan?.effective,report.sync?.uncertaintyMs]);
    return rows.map(r=>r.map(quote).join(',')).join('\r\n');
  }
  class Monitor extends Runner{
    constructor(options){
      super(options);this.status='Connect USB, then Play & listen to collect timing data.';this.ending=false;this.timer=null;
    }
    notify(message){this.status=this.message=message;this.update(this);}
    onFrame(frame){
      if(!this.running||!this.report)return;
      if(this.report.frames.length<50000)this.report.frames.push({t:frame.t,rms:frame.fastRms??frame.rms,hz:frame.hz,confidence:frame.confidence,clip:frame.clip});else this.report.truncatedFrames=true;
      for(const onset of frame.onsets||[])if(this.report.onsets.length<10000)this.report.onsets.push({...onset});else this.report.truncatedOnsets=true;
      if(this.report.notes.length&&this.clock()-(this.lastUi||0)>250){this.lastUi=this.clock();analyse(this.report);this.update(this);}
    }
    onLine(line){
      // Runner resolves pending read-only requests and handles restart cancellation.
      super.onLine(line);
      if(!this.running||!this.report)return;
      const fields=line.slice(line.indexOf(' ')+1).split('|');
      if(line.startsWith('R ')){
        this.report.plan={song:Number(fields[0]),requested:Number(fields[1]),effective:Number(fields[2]),limit:Number(fields[3]),limitingNote:Number(fields[4]),neededMs:Number(fields[5]),speedPct:Number(fields[6]),mode:fields[8]==='A'?'adaptive':'strict',plannedGaps:Number(fields[9])||0,addedGapMs:Number(fields[10])||0,durationMs:Number(fields[11])||0,rampMs:Number(fields[12])||0,profile:fields[13]||'quintic'};
      }else if(line.startsWith('N ')){
        if(fields.length<5){this.cancel('Firmware note timestamps are missing');return;}
        const performed=Number(fields[6])||0,score=Number(fields[7])||0;
        this.report.notes.push({index:Number(fields[0]),fret:Number(fields[1]),firmwareLateMs:Number(fields[2]),scheduledMs:Number(fields[3]),actualMs:Number(fields[4]),encoderPeak:Number(fields[5])||0,performedSpacingMs:performed,scoreSpacingMs:score,extraGapMs:Math.max(0,performed-score),holdTargetMs:Number(fields[8])||0});
        analyse(this.report);this.notify('Listening: note '+(Number(fields[0])+1)+', board '+Number(fields[2])+' ms late.');
      }else if(line.startsWith('T ')){
        this.report.events.push({type:'phase',index:Number(fields[0]),phase:fields[1],boardMs:Number(fields[2]),deadlineMs:Number(fields[3])});
      }else if(line.startsWith('E ')){
        this.report.events.push({type:Number(fields[0])===0?'encoder recovery':'encoder alert',band:Number(fields[0]),errorDeg:Number(fields[1]),phase:fields[2],index:Number(fields[3]),boardMs:Number(fields[4])});
      }else if(line.startsWith('DFENC ')){
        this.report.encoderFault={errorDeg:Number(fields[0]),commandedDeg:Number(fields[1]),measuredDeg:Number(fields[2]),moving:!!Number(fields[3]),phase:fields[4],index:Number(fields[5]),boardMs:Number(fields[6]),limitDeg:Number(fields[7]),requiredDurationMs:Number(fields[8])};
      }else if(line.startsWith('S ')){
        let s;try{s=JSON.parse(line.slice(2));}catch{return;}
        if(this.report.encoder.length<10000)this.report.encoder.push({hostMs:this.clock(),boardMs:s.clock,errorDeg:s.enc&&s.encValid?s.encErr:null,phase:s.phase,note:s.idx,moving:s.encMoving,movingLimitDeg:s.encMoveDeg,movingLimitMs:s.encMoveMs});else this.report.truncatedEncoder=true;
      }else if(line.startsWith('DFAULT ')){
        this.report.fault={index:Number(fields[0]),phase:fields[1],boardMs:Number(fields[2]),reason:fields.slice(3).join('|')};this.finish(false,'Stopped at note '+(Number(fields[0])+1)+' during '+fields[1]+': '+fields.slice(3).join('|'));
      }else if(line.startsWith('DONE '))this.finish(true,'Song finished. Timing data is ready.');
      else if(line==='OK stopped')this.finish(false,'Playback stopped. Partial data is ready.');
      else if(line.startsWith('ERR ')&&!this.pending)this.finish(false,line.slice(4));
    }
    async start(song,bpm){
      if(this.running)throw new Error('A listening session is already running');
      if(!this.connected())throw new Error('Connect USB first');
      if(!this.mic.ready)throw new Error('Enable the microphone first');
      this.running=true;this.ending=false;this.abort=new AbortController();const signal=this.abort.signal;
      this.report={version:2,startedAt:new Date().toISOString(),completed:false,plan:null,sync:null,notes:[],events:[],encoder:[],frames:[],onsets:[],
        timingNote:'Sound timing is estimated. Command-to-sound delay includes servo travel and microphone/browser latency; input latency is not calibrated. No onset is reported when no clear match exists.'};
      this.notify('Checking microphone and playback settings…');
      try{
        await this.request('PING',s=>s==='OK pong',signal);
        await this.request('CFG',s=>s==='CEND',signal);
        const state=await this.freshState(signal);this.assertState(state);
        if(!(state.rhythm>=2))throw new Error('Upload the updated variable-spacing firmware before collecting song timing');
        if(state.busy)throw new Error('Wait until movement finishes');
        this.report.settings=Object.fromEntries(['mmPerRev','spoolMm','slidePPR','pressPPR','slideSpeed','pressSpeed','slideAccel','pressAccel','settleMs','pickFast','pickPos1','pickPos2','pickSpeed','songSpeedPct','songHoldMs','songSpacing','songGatePct','songProfile','songRampMs','encMoveDeg','encMoveMs'].map(key=>[key,this.getConfig(key)]));
        this.report.frets=this.getFrets().map(r=>({fret:Number(r[0]),mm:Number.parseFloat(r[1]),depth:Number.parseFloat(r[2]),trim:Number.parseFloat(r[3])}));
        let best=null;
        for(let i=0;i<5;i++){
          const sent=this.clock();const reply=await this.request('SYNC',s=>s.startsWith('K '),signal),received=this.clock();
          const candidate={boardMs:Number(reply.slice(2)),hostMs:(sent+received)/2,uncertaintyMs:(received-sent)/2};
          if(!best||candidate.uncertaintyMs<best.uncertaintyMs)best=candidate;
        }
        this.report.sync=best;
        const background=await this.mic.collect(500,signal);
        if(!background.length)throw new Error('No microphone samples arrived. Check browser input and microphone permission.');
        this.report.backgroundRms=median(background.map(f=>f.fastRms??f.rms));
        await this.request('PLAN '+song+' '+bpm,s=>s.startsWith('R '),signal);
        await this.request('PLAY '+song+' '+bpm,s=>s.startsWith('OK playing '),signal);
        this.notify('Playing and listening at base '+this.report.plan.effective.toFixed(1)+' BPM · '+this.report.plan.mode+' spacing.');
        this.timer=setInterval(()=>{
          if(!this.running||this.ending)return;
          if(!this.mic.ready){this.cancel('Microphone stopped');return;}
          if(this.pending)return;
          this.request('STATE',s=>s.startsWith('S '),signal,2500).catch(e=>{if(this.running)this.cancel(e.message);});
        },600);
      }catch(e){this.cancel(e.message);}
      return this.report;
    }
    finish(completed,message){
      if(!this.running||this.ending)return;
      this.ending=true;clearInterval(this.timer);this.timer=null;
      setTimeout(()=>{if(!this.running)return;this.running=false;this.ending=false;
        this.report.completed=completed;this.report.finishedAt=new Date().toISOString();analyse(this.report);this.notify(message);},completed?300:0);
    }
    cancel(reason='Stopped',sendStop=true){
      if(!this.running)return;
      this.abort.abort(new Error(reason));clearInterval(this.timer);this.timer=null;
      if(sendStop)Promise.resolve().then(()=>this.send('STOP')).catch(()=>{});
      this.report.error=reason;this.running=false;this.ending=false;this.report.completed=false;this.report.finishedAt=new Date().toISOString();analyse(this.report);this.notify(reason);
    }
  }
  function attach(options){
    const $=options.$;let busyMic=false,startGeneration=0;
    const mic=new Microphone({fast:true,onFrame:frame=>{
      const rms=frame.fastRms??frame.rms;$('smMeter').value=Math.min(1,rms*4);
      $('smInput').textContent=rms>1e-7?'Input '+(20*Math.log10(rms)).toFixed(1)+' dBFS'+(frame.clip>.01?' · CLIPPING':''):'No audio signal: check input selection or mute';
      monitor.onFrame(frame);
    },onLost:message=>{monitor.cancel(message);$('smInput').textContent=message;}});
    const number=x=>finite(x)?x.toFixed(1):'—';
    function render(m){
      $('smStatus').textContent=m.status;
      $('smPlay').disabled=m.running||busyMic;$('smEnable').disabled=m.running||busyMic;$('smDevice').disabled=m.running||busyMic;
      $('smCsv').disabled=$('smJson').disabled=!m.report?.notes.length;
      const body=$('smRows');body.textContent='';
      for(const n of m.report?.notes||[]){
        const tr=document.createElement('tr');
        for(const text of [n.index+1,n.fret||'Open',number(n.firmwareLateMs),number(n.preparationMarginMs),number(n.extraGapMs),number(n.holdTargetMs),number(n.acousticDelayMs),number(n.extraAcousticDelayMs),number(n.encoderPeak),n.result||'Listening…']){
          const td=document.createElement('td');td.textContent=String(text);tr.appendChild(td);
        }body.appendChild(tr);
      }
      if(m.report?.summary){const s=m.report.summary;$('smSummary').textContent=s.notes+' notes · '+s.matched+' sound onsets matched · maximum board lateness '+s.maxBoardLateMs+' ms · encoder peak '+s.maxEncoderErrorDeg.toFixed(1)+'° · '+(m.report.plan?.plannedGaps||0)+' planned gaps';}
    }
    const monitor=new Monitor({...options,mic,update:render});
    async function enable(){
      if(monitor.running||busyMic)return false;
      busyMic=true;render(monitor);$('smInput').textContent='Waiting for microphone permission…';
      try{await mic.enable($('smDevice').value);const devices=await mic.devices();const active=mic.stream.getAudioTracks()[0]?.getSettings?.().deviceId;
        $('smDevice').textContent='';$('smDevice').add(new Option('System default microphone',''));
        devices.forEach((d,i)=>$('smDevice').add(new Option(d.label||'Microphone '+(i+1),d.deviceId)));
        if(active)$('smDevice').value=active;return true;
      }catch(e){$('smInput').textContent=e.message;return false;}finally{busyMic=false;render(monitor);}
    }
    $('smEnable').onclick=enable;$('smDevice').onchange=enable;
    $('smPlay').onclick=async()=>{
      if(monitor.running||busyMic)return;const generation=++startGeneration;
      try{
        if(!options.connected())throw new Error('Connect USB first');
        if(options.blocked?.())throw new Error('Stop the fret sound test before starting playback listening');
        if(!mic.ready&&!await enable())return;if(generation!==startGeneration)return;
        await monitor.start(Number($('songSel').value),Number($('bpm').value));
      }catch(e){monitor.notify(e.message);}
    };
    $('smOff').onclick=async()=>{++startGeneration;monitor.cancel('Microphone switched off');await mic.close();$('smInput').textContent='Microphone off';};
    function download(ext,data,type){const url=URL.createObjectURL(new Blob([data],{type})),a=document.createElement('a');a.href=url;a.download='guitar-song-timing-'+new Date().toISOString().replaceAll(':','-')+'.'+ext;a.click();setTimeout(()=>URL.revokeObjectURL(url),1000);}
    $('smCsv').onclick=()=>download('csv',csv(monitor.report),'text/csv;charset=utf-8');
    $('smJson').onclick=()=>download('json',JSON.stringify(monitor.report,null,2),'application/json');
    render(monitor);
    return {get running(){return monitor.running||busyMic;},monitor,
      onLine:line=>monitor.onLine(line),
      cancel(message,sendStop){++startGeneration;monitor.cancel(message,sendStop);if(busyMic)mic.close().catch(()=>{});},
      async close(){++startGeneration;monitor.cancel('Page closed');await mic.close();}
    };
  }
  const exported={analyse,csv,Monitor,attach};root.GuitarSongMonitor=exported;
  if(typeof module!=='undefined'&&module.exports)module.exports=exported;
})(globalThis);
