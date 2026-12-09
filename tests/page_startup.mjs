// Executes both browser scripts, including navigation and microphone-panel initialization,
// against a minimal DOM. It never requests real USB or microphone access.
import vm from 'node:vm';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
const html=readFileSync(new URL('../web/guitar_control.html',import.meta.url),'utf8');
class Element{
  constructor(tag='div',id=''){this.tagName=tag;this.id=id;this.children=[];this.options=[];this.attrs={};this.dataset={};this.style={};this.hidden=false;this._text='';this._value='';this.className='';
    this.classList={contains:c=>this.className.split(' ').includes(c),add:c=>{this.className+=' '+c;},toggle:c=>{if(this.className.includes(c)){this.className=this.className.replace(c,'');return false;}this.className+=' '+c;return true;}};
  }
  get textContent(){return this._text;}set textContent(v){this._text=String(v);this.children=[];this.options=[];}
  get value(){return this._value||this.options[0]?.value||'';}set value(v){this._value=String(v);}
  appendChild(el){this.children.push(el);return el;}append(...els){this.children.push(...els);}add(el){this.options.push(el);}
  setAttribute(k,v){this.attrs[k]=v;}removeAttribute(k){delete this.attrs[k];}
  querySelectorAll(){return[];}querySelector(s){if(s==='h2')return this.heading;return null;}
}
const elements=new Map();
for(const match of html.matchAll(/<([\w-]+)[^>]*\bid="([^"]+)"[^>]*>/g)){
  const el=new Element(match[1],match[2]);el.hidden=/\bhidden\b/.test(match[0]);
  el.value=match[0].match(/\bvalue="([^"]*)"/)?.[1]||'';elements.set(el.id,el);
}
const cards=['slide','press','fret-press','fret-test','pick','song','motion-tests','settings'].map(id=>elements.get(id));
cards.forEach(card=>card.heading=new Element('h2'));
const links=cards.map(card=>{const el=new Element('a');el.hash='#'+card.id;el.textContent=card.id;return el;});
const events={};
const document={hidden:false,activeElement:null,
  getElementById:id=>elements.get(id)||null,createElement:tag=>new Element(tag),
  querySelectorAll:s=>s==='nav a'?links:s==='main > .card'||s==='main section.card'?cards:[],
  querySelector:s=>s==='nav [aria-current]'?links.find(l=>l.attrs['aria-current']):null,
  addEventListener:(name,fn)=>{events[name]=fn;}};
const context=vm.createContext({console,document,location:{hash:'#fret-test'},navigator:{},performance,AbortController,
  setTimeout,clearTimeout,setInterval,clearInterval,URL,Blob,Option:class extends Element{constructor(text,value){super('option');this.textContent=text;this.value=value;}},
  window:{addEventListener:(name,fn)=>{events[name]=fn;}}});
vm.runInContext(readFileSync(new URL('../web/fret_test.js',import.meta.url),'utf8'),context);
vm.runInContext(readFileSync(new URL('../web/song_monitor.js',import.meta.url),'utf8'),context);
vm.runInContext(readFileSync(new URL('../web/press_defaults.js',import.meta.url),'utf8'),context);
vm.runInContext(readFileSync(new URL('../web/motion_tests.js',import.meta.url),'utf8'),context);
vm.runInContext(html.match(/<script>([\s\S]*?)<\/script>/)[1],context);
const run=code=>vm.runInContext(code,context);

const matchingConfig={spoolMm:15.8,mmPerRev:80,slidePPR:1600,pressPPR:1600,ropeFollowPct:100,slideSpeed:700,slideAccel:3998.54,pressSpeed:604.8,pressAccel:1400,followSpeed:5600,followAccel:31500};
const matching=cfg=>run('matchedMotionLimits(k=>('+JSON.stringify(cfg)+')[k])');
let matched=matching(matchingConfig);
assert.ok(Math.abs(matched.speed-83.3904354)<.0001);assert.ok(Math.abs(matched.accel-193.0334153)<.0001);
assert.ok(Math.abs(matched.ratio*100-725.2630318)<.0001);
matched=matching({...matchingConfig,slideSpeed:10,slideAccel:20});assert.equal(matched.speed,10);assert.equal(matched.accel,20);
matched=matching({...matchingConfig,spoolMm:31.6});assert.ok(Math.abs(matched.speed-166.7808708)<.0001);
matched=matching({...matchingConfig,ropeFollowPct:50});assert.ok(Math.abs(matched.speed-166.7808708)<.0001);
matched=matching({...matchingConfig,ropeFollowPct:0});assert.equal(matched.speed,700);assert.equal(matched.shaftSpeed,0);
run('cfgList='+JSON.stringify(Object.entries(matchingConfig).map(([k,v])=>[k,'Test',k,String(v)]))+';renderMatchedMotion()');
assert.match(elements.get('matchedMotion').textContent,/83.39 mm\/s/);assert.match(elements.get('matchedMotion').textContent,/193.03/);assert.match(elements.get('matchedMotion').textContent,/725.26/);
assert.equal(run('applyMatchedProfile()'),false);assert.match(elements.get('log').textContent,/upload the matched-motion firmware/);
run('cfgList=[]');
assert.equal(elements.get('fret-test').hidden,false);assert.equal(elements.get('slide').hidden,true);
for(const id of ['ftStart','ftContinue','ftStop','ftMic','ftMicOff','ftCsv','ftJson'])assert.equal(typeof elements.get(id).onclick,'function',id);
for(const id of ['mtTravel','mtLoaded','mtStop','mtApply','mtDownload'])assert.equal(typeof elements.get(id).onclick,'function',id);
assert.equal(elements.get('mtApply').disabled,true);await elements.get('mtTravel').onclick();assert.match(elements.get('mtStatus').textContent,/Connect USB/);
assert.equal(elements.get('ftContinue').disabled,true);
assert.equal(elements.get('savePress').hidden,false);assert.equal(elements.get('savePress').disabled,true);
assert.equal(elements.get('fpSaveCurrent').hidden,false);assert.equal(elements.get('fpSaveCurrent').disabled,true);
for(const id of ['pdCalculate','pdApply','pdExport'])assert.equal(typeof elements.get(id).onclick,'function',id);
assert.equal(elements.get('pdApply').disabled,true);
run(`onLine('F 1|300|237.8|nan');onLine('F 2|280|238.1|nan');onLine('FEND')`);

// A second complete response must replace the prior fret snapshot, including
// unsolicited refreshes from startup and concurrent CFG/SET acknowledgements.
run(`for(let n=1;n<=12;n++)onLine('F '+n+'|'+(320-n*10)+'|90|nan');onLine('FEND');`);
run(`for(let n=1;n<=12;n++)onLine('F '+n+'|'+(320-n*10)+'|90|nan');onLine('FEND');`);
assert.equal(elements.get('fretTable').children.length,12,'repeated FRETS must show exactly 12 rows');
assert.equal(run('new Set(fretList.map(r=>r[0])).size'),12);
run(`fretRows=[];onLine('F 1|300|237.8|nan');onLine('F 2|280|238.1|nan');onLine('FEND');`);
assert.match(elements.get('ftSavedCount').textContent,/2\/12 fret positions/);
assert.equal(typeof run('fretTest.runner.run'),'function');
await elements.get('ftStart').onclick();assert.match(elements.get('ftStatus').textContent,/Connect USB/);
await elements.get('ftMic').onclick();assert.match(elements.get('ftMicLive').textContent,/unavailable/);
run(`fretTest.runner.results=[{fret:1,depth:237.8,expectedHz:349.228231,expectedNote:'F4',audio:{hz:350,note:'F4',differenceHz:.771769,cents:3.8,status:'PASS'},peakPressError:3.2,heldError:.7,encoderStatus:'Difference observed'}];fretTest.runner.notify('Preview result');`);
assert.equal(elements.get('ftRows').children.length,1);assert.equal(elements.get('ftRows').children[0].children.length,7);
assert.equal(elements.get('ftRows').children[0].children[6].textContent,'PASS');
assert.equal(elements.get('ftEncoderRows').children[0].children[1].textContent,'3.20°');
assert.equal(elements.get('ftCurrentTitle').textContent,'Fret 1 · F4');assert.equal(elements.get('ftExpected').textContent,'349.23 Hz');
assert.match(elements.get('ftDifference').textContent,/\+0.77 Hz/);
const paused=run('fretTest.runner.waitForContinue(2,new AbortController().signal)');
assert.equal(elements.get('ftContinue').disabled,false);assert.match(elements.get('ftContinue').textContent,/fret 2/);
elements.get('ftContinue').onclick();await paused;assert.equal(elements.get('ftContinue').disabled,true);
assert.equal(elements.get('ftCsv').disabled,false);
assert.equal(typeof events.visibilitychange,'function');assert.equal(typeof events.pagehide,'function');
// Start requests the microphone itself. A global STOP while its permission prompt
// is pending must cancel the start, even if access is granted afterward.
let grant,streamStopped=false,audioContexts=0;
context.navigator.mediaDevices={getUserMedia:()=>new Promise(resolve=>{grant=resolve;})};
context.AudioContext=class{constructor(){audioContexts++;}};
const commands=[];context.testWrite=command=>commands.push(command.trim());
run('connected=true;writer={write:async command=>testWrite(command)}');
const start=elements.get('ftStart').onclick();
await new Promise(resolve=>setImmediate(resolve));assert.equal(typeof grant,'function');
assert.equal(elements.get('ftStop').disabled,false);assert.equal(run('fretTest.running'),true);
await run("tx('STOP')");
const track={readyState:'live',stop(){streamStopped=true;this.readyState='ended';}};
grant({getTracks:()=>[track],getAudioTracks:()=>[track]});await start;
assert.equal(streamStopped,true);assert.equal(audioContexts,0);assert.deepEqual(commands,['STOP']);
assert.equal(run('fretTest.running'),false);
run("cfgRows=[['old-setting']];fretRows=[['old-fret']]");
await run("fretTest.runner.send('CFG')");assert.equal(run('cfgRows.length'),0);
await run("fretTest.runner.send('FRETS')");assert.equal(run('fretRows.length'),0);
run("onLine('E 20|22.5|press|3|1000')");assert.equal(elements.get('encoderAlert').hidden,false);assert.match(elements.get('encoderAlert').textContent,/22.5/);
run("onLine('OK neutral set')");assert.equal(elements.get('encoderAlert').hidden,true);
run("onLine('E 0|2.1|press|3|1040')");assert.match(elements.get('encoderAlert').textContent,/returned/);
const faultState={mm:10,homed:1,sw:0,homing:0,neu:0,off:30,fret:1,busy:0,en:[1,1,1],pick:80,song:0,encBand:30,encAlertErr:57.1,faultEncValid:1,faultEncErr:57.1,faultEncCmd:200,faultEncMeasured:142.9};
run('status('+JSON.stringify(faultState)+')');assert.match(elements.get('encoderAlert').textContent,/at the stop/);assert.match(elements.get('encoderAlert').textContent,/142.9/);
run("onLine('R 9|120|72.4|72.4|3|232|200|120')");assert.match(elements.get('songPlan').textContent,/120.0 BPM → 72.4 BPM/);
assert.equal(typeof elements.get('smPlay').onclick,'function');assert.equal(typeof elements.get('smEnable').onclick,'function');
run("onLine('R 9|120|120|8.7|21|1720|200|120|A|18|18000|30000|80|smooth cruise')");
assert.match(elements.get('songPlan').textContent,/base 120.0 BPM/);assert.match(elements.get('songPlan').textContent,/18 planned gaps/);
// Exercise the complete page, ownership guard, acknowledgements, and readback for Apply.
const dpm=360/(Math.PI*17),cfg={pressDeg:35*dpm,spoolMm:17,mmPerRev:80,slidePPR:1600,pressPPR:1600,ropeFollowPct:100,maxTravelMm:330};
const saved=Array.from({length:12},(_,i)=>[String(i+1),String(300-i*20),(i?220:Math.round(cfg.pressDeg*10)/10).toFixed(1),'nan']);
const board={mm:300,homed:1,neu:1,homing:0,busy:0,song:0,fret:1,off:36*dpm,en:[1,1,1],pick:80,enc:1,encValid:1,encErr:0,cmdDeg:36*dpm,measuredDeg:36*dpm,rhythm:2};
const calibrationCommands=[],emit=line=>run('onLine('+JSON.stringify(line)+')');
context.testWrite=raw=>{const cmd=raw.trim();calibrationCommands.push(cmd);queueMicrotask(()=>{
  if(cmd==='STATE')emit('S '+JSON.stringify(board));
  else if(cmd==='CFG'){for(const [key,val]of Object.entries(cfg))emit('C '+key+'|Test|'+key+'|'+val);emit('CEND');}
  else if(cmd==='FRETS'){for(const row of saved)emit('F '+row.join('|'));emit('FEND');}
  else if(cmd==='CAP pressDeg'){cfg.pressDeg=board.off;emit('OK pressDeg = '+board.off.toFixed(3));}
  else if(cmd.startsWith('FPRESS ')){const [,n,depth]=cmd.split(' ');saved[Number(n)-1][2]=depth;emit('OK fret '+n+' press depth '+depth+' deg');}
  else throw new Error('Unexpected calibration command: '+cmd);
});};
await run("tx('CFG')");await run("tx('FRETS')");await run("tx('STATE')");
await run('capturePress()');assert.match(elements.get('pdStatus').textContent,/Saved fret 1/);
assert.ok(calibrationCommands.includes('CAP pressDeg'));
elements.get('pdEnd').value='28';const count=calibrationCommands.length;elements.get('pdCalculate').onclick();
assert.equal(calibrationCommands.length,count);assert.equal(elements.get('pdApply').disabled,false);
assert.equal(elements.get('pdPreview').children[0].children.length,13);
const applying=elements.get('pdApply').onclick();assert.equal(await run("tx('GOTO 100')"),false);await applying;
assert.match(elements.get('pdStatus').textContent,/Applied and verified 12/);
assert.equal(calibrationCommands.filter(c=>c.startsWith('FPRESS ')).length,13);
assert.equal(calibrationCommands.filter(c=>c==='FRETS').length,4); // initial, capture, pre-apply, final readback; no unsolicited resets
assert.ok(!calibrationCommands.some(c=>c.startsWith('GOTO')));
run('lastS={rhythm:1}');assert.equal(run('playSong()'),false);assert.match(elements.get('log').textContent,/upload the updated variable-spacing/);
await events.pagehide();
console.log('PASS complete page startup, Start/Continue controls, result rendering, and Stop during microphone permission');
