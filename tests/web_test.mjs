import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {execFileSync} from 'node:child_process';
import vm from 'node:vm';
import path from 'node:path';
import {fileURLToPath} from 'node:url';

const here=path.dirname(fileURLToPath(import.meta.url));
const html=readFileSync(path.join(here,'../web/guitar_control.html'),'utf8');
const source=html.match(/<script>([\s\S]*?)<\/script>/)[1];
new vm.Script(source); // also check the unmodified navigation/startup portion's syntax
// Browser startup/navigation is excluded; test the actual USB command and response functions.
const script=source.slice(0,source.indexOf("jogRow('slideJog'"));
const nodes=new Map();
function node(id) {
  if(!nodes.has(id)) nodes.set(id,{value:'',textContent:'',innerHTML:'',className:'',hidden:false,dataset:{},options:[],
    classList:{contains(){return false;}},append(){},appendChild(){},style:{}});
  return nodes.get(id);
}
const buttons=[{disabled:false},{disabled:false}];
const writes=[];
const context=vm.createContext({console,Math,JSON,Number,String,parseFloat,isNaN,isFinite,setTimeout(){},clearInterval(){},
  setInterval(){},document:{getElementById:node,activeElement:null,querySelectorAll(){return buttons;}},navigator:{}});
vm.runInContext(script,context);
vm.runInContext(`writer={write: async command => testWrite(command)};
  renderCfg=()=>{}; renderFrets=()=>{}; renderFretPress=()=>{}; renderSong=()=>{}; fillSongs=()=>{};`,context);
context.testWrite=cmd=>writes.push(cmd.trim());
function run(s){return vm.runInContext(s,context);}
function line(s){context.reply=s;run('onLine(reply)');}
const exe=process.argv[2];
if(exe){
  const output=execFileSync(exe,['protocol'],{encoding:'utf8'});
  for(const reply of output.trim().split(/\r?\n/)) line(reply);
  assert.equal(run('cfgList.length'),31);
  assert.equal(run('fretList.length'),12);
  assert.equal(run('songList.length'),15);
  assert.equal(run('lastS.homed'),1);
  assert.match(node('status').innerHTML,/commanded 0.0/);
}
run(`cfgList=[['spoolMm','Press','Spool','17'],['pressDeg','Press','Depth','90']];
  fretList=[['2','100','51.3','nan']];`);
node('fpFret').value='2'; node('fpStep').value='0.5';
await run('fpGo()');
assert.deepEqual(writes.splice(0),['FRET 2 51.3']);
assert.equal(run('fpPending'),true); assert.equal(node('fpAsk').hidden,true);
const state={mm:100,homed:1,sw:0,homing:0,neu:1,off:20,fret:2,enc:1,encValid:1,encErr:0,cmdDeg:20,measuredDeg:20,
  busy:1,en:[1,1,1],pick:80,song:0,idx:0,n:0,bpm:100,late:0,lmax:0};
line('S '+JSON.stringify(state)); run('fpSave()'); assert.equal(writes.length,0);
state.busy=0;state.off=51.3;line('S '+JSON.stringify(state));
assert.equal(node('fpAsk').hidden,false);assert.equal(run('fpPending'),false);
run('fpAdjust(1)'); assert.match(writes.shift(),/^PRESSTO 54.7$/); assert.equal(run('fpPending'),true);
run('fpSave()'); assert.equal(writes.length,0);
state.off=54.675;line('S '+JSON.stringify(state));
run('fpSave()');assert.equal(writes.shift(),'FPRESS 2 54.7');
assert.match(node('fpInfo').textContent,/Saving/);
line('OK fret 2 press depth 54.7 deg');
assert.match(node('fpInfo').textContent,/54.7/);
// The ACK requests the updated fret table through the ordinary serial workflow.
assert.equal(writes.shift(),'FRETS');
state.off=0;line('S '+JSON.stringify(state));assert.equal(node('fpDeg').textContent,'0.0');
await run("tx('STOP')");assert.equal(writes.shift(),'STOP');
line('OK stopped');assert.equal(node('fpAsk').hidden,true);
// A manual completed position can be saved without opening Go and press first.
state.off=37.125;line('S '+JSON.stringify(state));
assert.equal(node('fpSaveCurrent').disabled,false);assert.equal(node('savePress').disabled,true);
state.fret=1;line('S '+JSON.stringify(state));assert.equal(node('savePress').disabled,false);
await run('capturePress()');assert.deepEqual(writes.splice(0),['CAP pressDeg']);
assert.match(node('pressInfo').textContent,/Saving/);
line('OK pressDeg = 37.125');assert.match(node('pressInfo').textContent,/Saved.*37.125/);
assert.deepEqual(writes.splice(0),['CFG','FRETS']);
state.fret=2;state.busy=1;line('S '+JSON.stringify(state));await run('capturePress()');run('fpSave()');
assert.equal(writes.length,0);assert.equal(node('savePress').disabled,true);assert.equal(node('fpSaveCurrent').disabled,true);
state.busy=0;state.fret=3;line('S '+JSON.stringify(state));run('fpSave()');assert.equal(writes.length,0);
assert.equal(node('fpSaveCurrent').disabled,true);
state.fret=2;line('S '+JSON.stringify(state));run('fpSave()');assert.deepEqual(writes.splice(0),['FPRESS 2 37.1']);
run('captureTouch()');assert.equal(writes.shift(),'CAP touchDeg');assert.equal(writes.shift(),'CFG');
state.encValid=0;line('S '+JSON.stringify(state));assert.match(node('status').innerHTML,/reference lost/);
node('ropeMm').value='1.25';run('ropeMove(1)');run('ropeMove(-1)');
assert.deepEqual(writes.splice(0),['WIND 1.25','WIND -1.25']);
// Exercise the literal commands wired directly to existing buttons.
for(const command of ['HOME','NEUTRAL','PRESS 0','PRESS 1','PRESS 2','PLUCK','FARLIMIT','PICKPOS 1','PICKPOS 2','ENALL 0','ENALL 1']) {
  assert.ok(html.includes(`tx('${command}')`),`missing control ${command}`);
}
assert.ok(html.includes('baudRate: 115200'));
assert.ok(!/PROBEALL|PROBE |autotune/i.test(html));
assert.ok(html.includes('src="fret_test.js"'));
assert.ok(html.includes('id="fret-test"'));
run('fretTest={running:true,cancel:(reason,sendStop)=>{testCancel(reason,sendStop)}}');
let cancelled=0; context.testCancel=(reason,sendStop)=>{assert.equal(sendStop,false);cancelled++;};
assert.equal(await run("tx('PRESSTO 300')"),false); assert.equal(writes.length,0);
assert.equal(await run("tx('FPRESS 2 90')"),false); assert.equal(writes.length,0);
await run("tx('STATE')");assert.equal(writes.shift(),'STATE');
await run("tx('STOP')");assert.equal(writes.shift(),'STOP');assert.equal(cancelled,1);
await run("tx('ENALL 0')");assert.equal(writes.shift(),'ENALL 0');assert.equal(cancelled,2);
run('fretTest=null;songMonitor={running:true,cancel:(reason,sendStop)=>testCancel(reason,sendStop)}');
assert.equal(await run("tx('GOTO 100')"),false);assert.equal(writes.length,0);
await run("tx('STATE')");assert.equal(writes.shift(),'STATE');
await run("tx('STOP')");assert.equal(writes.shift(),'STOP');assert.equal(cancelled,3);
console.log('PASS website command/response and manual calibration workflow');
