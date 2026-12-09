// Two no-microphone motion tests. Firmware owns pulses, guards and temporary limits.
(function(root){
'use strict';
const api=root.GuitarFretTest||(typeof require==='function'?require('./fret_test.js'):null);
const close=(a,b)=>Number.isFinite(a)&&Math.abs(a-b)<=Math.max(.02,Math.abs(b)*1e-5);
const KEYS=['slideSpeed','slideAccel','pressSpeed','pressAccel','followSpeed','followAccel','songSpeedPct'];
function profile(values){
 const p={slideSpeed:Number(values.slideSpeed),slideAccel:Number(values.slideAccel),pressSpeed:Number(values.pressSpeed),pressAccel:Number(values.pressAccel)};
 for(const [k,lo,hi]of [['slideSpeed',1,5000],['slideAccel',10,100000],['pressSpeed',1,10000],['pressAccel',10,200000]])if(!Number.isFinite(p[k])||p[k]<lo||p[k]>hi)throw new Error('Check '+k+' test limit');
 return {...p,followSpeed:p.pressSpeed,followAccel:p.pressAccel,songSpeedPct:100};
}
class MotionRunner extends api.Runner{
 constructor(options){super(options);this.getBench=options.getBench||(()=>null);this.blocked=options.blocked||(()=>false);this.passes=new Map();this.history=[];this.message='Run both tests with the same limits, review the results, then Apply.';this.lastRun=null;}
 assertState(s){
  if(!s.homed||!s.neu||s.homing||s.song||!s.en?.[0]||!s.en?.[1]||!s.enc||!s.encValid||![s.encErr,s.cmdDeg,s.measuredDeg].every(Number.isFinite)||(this.trialRequired&&s.trial!==1))throw new Error('Home, Set neutral and keep slide/press motors and encoder on');
  const b=this.getBench();if(!b||b.kind!=='single-string-bench'||b.protocol!==1)throw new Error('Fresh dedicated bench identity and diagnostics are required');
  for(const key of ['slideEncoder','pressEncoder']){const e=b[key];if(!e?.present||!e.magnetValid||!e.referenceValid||!Number.isFinite(e.ageUs)||e.ageUs<0||e.ageUs>100000)throw new Error('Both shaft encoders need healthy fresh sensors and established references: '+key);}
 }
 onLine(line){super.onLine(line);if(this.running&&line.startsWith('ERR '))this.cancel(line.slice(4));}
 signature(p){return JSON.stringify({p,geometry:['spoolMm','mmPerRev','slidePPR','pressPPR','ropeFollowPct','maxTravelMm','homeBackoffMm','pressDeg','slideRev','pressRev','songProfile','songRampMs'].map(k=>[k,this.getConfig(k)]),frets:this.getFrets()});}
 async home(signal){
  await this.request('HOME',l=>l.startsWith('OK homing'),signal);
  const end=this.clock()+120000;
  while(this.clock()<end){const s=await this.freshState(signal);if(!s.homing&&!s.busy){this.assertState(s);return s;}await this.delay(80,signal);}
  throw new Error('Home check timed out');
 }
 async move(command,label,fret,mm,depth,options,signal){
  this.phase=label+' at fret '+fret;this.notify(this.phase);
  await this.request('MOTIONRESET',l=>l==='OK motion stats reset',signal);
  await this.request(command,l=>l.startsWith(command.startsWith('FRET')?'OK going to ':'OK finger to '),signal);
  const s=await this.waitIdle(s=>Math.abs(s.mm-mm)<.65&&Math.abs(s.off-depth)<.65,signal,this.movementTimeout(mm,depth));
  await this.heldWait(options.holdMs,signal);const settled=await this.freshState(signal);this.assertState(settled);
  await this.request('BENCH',l=>l.startsWith('B '),signal);this.assertState(settled);const b=this.getBench();
  const press=b.pressEncoder.settledError,slide=b.slideEncoder.settledError;
  if(!Number.isFinite(press)||!Number.isFinite(slide)||!Number.isFinite(b.uptimeMs)||!Number.isFinite(settled.clock)||((b.uptimeMs-settled.clock)|0)<0)throw new Error('Fresh stopped dual-encoder comparison unavailable; cannot pass this action');
  const row={action:label,fret,motionMs:s.trialMoveMs,peakEncoderDeg:settled.trialPeak,settledEncoderDeg:press,settledSlideMm:slide,benchEvidence:JSON.parse(JSON.stringify(b)),pass:Math.abs(press)<=options.encoderTolerance&&Math.abs(slide)<=options.slideTolerance};
  this.results.push(row);this.update(this);
  if(!row.pass)throw new Error('A settled shaft error exceeds the chosen tolerance at fret '+fret);
 }
 async run(kind,values,options={}){
  if(this.running||this.blocked())throw new Error('Stop other playback or tests first');
  if(!this.connected())throw new Error('Connect USB first');
  const p=profile(values),o={rounds:1,pressRepetitions:3,holdMs:150,encoderTolerance:3.6,homeTolerance:2,slideTolerance:1,...options};
  if(![o.holdMs,o.encoderTolerance,o.homeTolerance,o.slideTolerance].every(Number.isFinite)||![1,2].includes(kind)||!Number.isInteger(o.rounds)||o.rounds<1||o.rounds>10||!Number.isInteger(o.pressRepetitions)||o.pressRepetitions<1||o.pressRepetitions>20||o.holdMs<50||o.holdMs>2000||o.encoderTolerance<.5||o.encoderTolerance>30||o.homeTolerance<.05||o.homeTolerance>20||o.slideTolerance<.1||o.slideTolerance>20)throw new Error('Check test repetitions, hold time and error tolerances');
  this.trialRequired=false;this.running=true;this.abort=new AbortController();const signal=this.abort.signal;this.results=[];this.current=null;this.runStart=this.clock();
  let began=false,success=false;const report={version:1,kind,startedAt:new Date().toISOString(),limits:p,options:o,microphone:false,plucking:false,rows:this.results,completed:false,settingsSaved:false};this.lastRun=report;this.history.push(report);this.update(this);
  try{
   let s=await this.freshState(signal);if(s.motionTests!==1)throw new Error('Upload the website motion-test firmware first');this.assertState(s);if(s.busy||s.trial)throw new Error('Wait for idle before starting');
   await this.request('CFG',l=>l==='CEND',signal);await this.request('FRETS',l=>l==='FEND',signal);
   const byNumber=new Map(this.getFrets().map(r=>[Number(r[0]),{fret:Number(r[0]),mm:Number.parseFloat(r[1]),depth:Number.isFinite(Number.parseFloat(r[2]))?Number.parseFloat(r[2]):this.getConfig('pressDeg')}]));
   for(const n of [1,5,12])if(!byNumber.has(n)||!Number.isFinite(byNumber.get(n).mm)||byNumber.get(n).mm<0||byNumber.get(n).mm>this.getConfig('maxTravelMm')||(kind===2&&(!Number.isFinite(byNumber.get(n).depth)||byNumber.get(n).depth<=0)))throw new Error('Save valid positions and press depths for frets 1, 5 and 12 first');
   if(new Set([1,5,12].map(n=>byNumber.get(n).mm.toFixed(2))).size!==3)throw new Error('Save three distinct fret positions for 1, 5 and 12');
   report.signature=this.signature(p);report.motionProfile={shape:this.getConfig('songProfile'),rampMs:this.getConfig('songRampMs')};report.geometry=Object.fromEntries(['spoolMm','mmPerRev','slidePPR','pressPPR','ropeFollowPct'].map(k=>[k,this.getConfig(k)]));report.savedLimitsBefore=Object.fromEntries(KEYS.map(k=>[k,this.getConfig(k)]));
   await this.request('MOTIONBEGIN '+kind,l=>l.startsWith('OK motion trial started'),signal);began=true;this.trialRequired=true;
   for(const [k,v]of Object.entries(p))await this.request('MOTIONSET '+k+' '+v,l=>l.startsWith('OK trial '+k+' = '),signal);
   await this.request('CFG',l=>l==='CEND',signal);
   for(const [key,value]of Object.entries(p))if(!close(this.getConfig(key),value))throw new Error('Temporary limit readback differs for '+key);
   report.temporaryLimitsReadback=Object.fromEntries(KEYS.map(k=>[k,this.getConfig(k)]));
   if(kind===1){
    this.phase='Home reference';this.notify('Establishing the home-switch reference with rope following');await this.home(signal);
    for(let r=0;r<o.rounds;r++)for(const n of [1,5,12,5,1]){const f=byNumber.get(n);await this.move('FRET '+n+' 0','Travel '+(r+1),n,f.mm,0,o,signal);}
    this.phase='Home return check';this.notify('Checking slider return at the home switch');s=await this.home(signal);report.returnErrorMm=s.trialHomeError;
    if(!Number.isFinite(report.returnErrorMm)||Math.abs(report.returnErrorMm)>o.homeTolerance)throw new Error('Slider return error exceeds the chosen home tolerance');
   }else{
    for(const n of [1,5,12]){const f=byNumber.get(n);await this.move('FRET '+n+' 0','Travel',n,f.mm,0,o,signal);
     for(let r=0;r<o.pressRepetitions;r++){
      await this.move('PRESS 1','Press '+(r+1),n,f.mm,f.depth,o,signal);
      await this.move('PRESS 0','Release '+(r+1),n,f.mm,0,o,signal);
     }
    }
   }
   success=true;
  }catch(e){report.error=e.message;report.failedPhase=this.phase;report.failureState={...this.getState()};this.passes.delete(kind);this.notify('Stopped: '+e.message);}
  finally{
   if(began){
    const cleanup=new AbortController();
    try{const ended=await this.request('MOTIONEND '+(success?1:0),l=>l.startsWith('OK motion trial '),cleanup.signal);if(success&&!ended.startsWith('OK motion trial passed')){success=false;report.error='Board rejected completion; saved settings restored';this.notify(report.error);}await this.request('CFG',l=>l==='CEND',cleanup.signal);for(const [key,value]of Object.entries(report.savedLimitsBefore))if(!close(this.getConfig(key),value))throw new Error('Previous limit was not restored: '+key);report.endState=await this.freshState(cleanup.signal);}
    catch(e){success=false;report.restoreError=e.message;this.passes.clear();this.notify('Test ended; settings restoration not confirmed. Stop, reconnect and read settings before moving.');try{await this.send('MOTIONEND 0');}catch{}}
   }
   report.completed=success;
   if(success){this.passes.set(kind,report);this.notify('Test '+kind+' passed. Saved settings restored. Run the other test with the same limits, then Apply.');}
   this.trialRequired=false;this.running=false;this.update(this);
  }
  return report;
 }
 canApply(values){try{const signature=this.signature(profile(values));return [1,2].every(n=>this.passes.get(n)?.completed&&this.passes.get(n).signature===signature);}catch{return false;}}
 async apply(values){
  if(this.running||this.blocked()||!this.canApply(values))throw new Error('Both tests must pass with these limits and current calibration before Apply');
  this.running=true;this.abort=new AbortController();const signal=this.abort.signal;this.update(this);
  try{
   const s=await this.freshState(signal);this.assertState(s);if(s.busy||s.trial||s.trialMask!==3)throw new Error('The board has no matching pair of passed tests; run both tests again');
   await this.request('MOTIONAPPLY',l=>l.startsWith('OK tested motion limits applied'),signal);await this.request('CFG',l=>l==='CEND',signal);
   const p=profile(values);for(const [k,v]of Object.entries(p))if(!close(this.getConfig(k),v))throw new Error('Saved limit readback differs for '+k);
   for(const run of this.passes.values()){run.settingsSaved=true;run.appliedAt=new Date().toISOString();}
   this.applied={at:new Date().toISOString(),limits:p,runs:[...this.passes.values()]};this.passes.clear();this.notify('Applied. Songs use these tested limits at 100%, with both motors synchronized.');return true;
  }finally{this.running=false;this.update(this);}
 }
}
function attach(options){
 const $=options.$,runner=new MotionRunner({...options,update:render});let activity=null;
 function values(){return Object.fromEntries([['slideSpeed','mtSlideSpeed'],['slideAccel','mtSlideAccel'],['pressSpeed','mtPressSpeed'],['pressAccel','mtPressAccel']].map(([k,id])=>[k,Number($(id).value)]));}
 function settings(){return {rounds:Number($('mtRounds').value),pressRepetitions:Number($('mtPressReps').value),holdMs:Number($('mtHold').value),encoderTolerance:Number($('mtEncoderTolerance').value),homeTolerance:Number($('mtHomeTolerance').value),slideTolerance:Number($('mtSlideTolerance').value)};}
 function render(){
  if(activity!==runner.running){activity=runner.running;options.onActivity?.(activity);}
  $('mtStatus').textContent=runner.message;
  try{const m=options.matchLimits?.(profile(values()));$('mtPreview').textContent=m?'Selected synchronized travel cap: '+m.speed.toFixed(2)+' mm/s, '+m.accel.toFixed(2)+' mm/s². Increase the limiting shaft setting to test faster travel.':'Connect USB to calculate synchronized travel limits.';}catch{$('mtPreview').textContent='Enter valid test limits.';}
  for(const id of ['mtTravel','mtLoaded','mtSaved','mtFaster','mtAcceleration'])$(id).disabled=runner.running;
  for(const id of ['mtSlideSpeed','mtSlideAccel','mtPressSpeed','mtPressAccel','mtRounds','mtPressReps','mtHold','mtEncoderTolerance','mtHomeTolerance','mtSlideTolerance'])$(id).disabled=runner.running;
  $('mtStop').disabled=!runner.running;$('mtApply').disabled=runner.running||!runner.canApply(values())||options.getState()?.trialMask!==3;$('mtDownload').disabled=runner.running||!runner.lastRun;
  $('mtRows').textContent='';for(const row of runner.results){const tr=document.createElement('tr');for(const v of [row.action,row.fret,Number.isFinite(row.motionMs)?row.motionMs+' ms':'Unavailable',Number.isFinite(row.peakEncoderDeg)?row.peakEncoderDeg.toFixed(2)+'°':'Unavailable',row.settledEncoderDeg.toFixed(2)+'°',row.settledSlideMm.toFixed(3)+' mm',row.pass?'PASS':'FAIL']){const td=document.createElement('td');td.textContent=String(v);tr.appendChild(td);}$('mtRows').appendChild(tr);}
  let signature;try{signature=runner.signature(profile(values()));}catch{}const passed=[1,2].filter(n=>runner.passes.get(n)?.completed&&runner.passes.get(n).signature===signature);$('mtSummary').textContent='Passed tests: '+(passed.join(', ')||'none')+(runner.lastRun?.returnErrorMm!==undefined?' · slider return error '+runner.lastRun.returnErrorMm.toFixed(3)+' mm':'');
 }
 async function run(kind){try{return await runner.run(kind,values(),settings());}catch(e){runner.notify(e.message);return null;}}
 $('mtTravel').onclick=()=>run(1);$('mtLoaded').onclick=()=>run(2);$('mtStop').onclick=()=>runner.cancel('Operator stopped test');
 $('mtApply').onclick=async()=>{try{await runner.apply(values());}catch(e){runner.notify(e.message);}};
 $('mtSaved').onclick=()=>{for(const [k,id]of [['slideSpeed','mtSlideSpeed'],['slideAccel','mtSlideAccel'],['pressSpeed','mtPressSpeed'],['pressAccel','mtPressAccel']])if(Number.isFinite(options.getConfig(k)))$(id).value=options.getConfig(k);runner.notify('Loaded the applied limits into the test fields. No movement.');};
 for(const [id,mult,keys]of [['mtFaster',1.2,['mtSlideSpeed','mtPressSpeed']],['mtAcceleration',1.3,['mtSlideAccel','mtPressAccel']]])$(id).onclick=()=>{for(const key of keys)$(key).value=(Number($(key).value)*mult).toFixed(2);render();};
 for(const id of ['mtSlideSpeed','mtSlideAccel','mtPressSpeed','mtPressAccel'])$(id).oninput=()=>render();
 $('mtDownload').onclick=()=>{const data={lastRun:runner.lastRun,history:runner.history,applied:runner.applied||null,passed:[...runner.passes.values()],currentLimits:values(),currentFrets:options.getFrets()},url=URL.createObjectURL(new Blob([JSON.stringify(data,null,2)],{type:'application/json'})),a=document.createElement('a');a.href=url;a.download='guitar-motion-tests.json';a.click();setTimeout(()=>URL.revokeObjectURL(url),1000);};
 render();return {runner,get running(){return runner.running;},onLine:l=>{runner.onLine(l);if(l.startsWith('S '))render();},cancel:(...a)=>runner.cancel(...a),refresh:render};
}
const exported={profile,MotionRunner,attach};root.GuitarMotionTests=exported;if(typeof module!=='undefined'&&module.exports)module.exports=exported;
})(globalThis);


