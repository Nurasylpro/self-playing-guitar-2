'use strict';
const {test}=require('node:test');const assert=require('node:assert/strict');const fs=require('node:fs');const path=require('node:path');const vm=require('node:vm');
const {Gate,encoderText,rawEncoderText}=require('../bench.js');
const state=()=>({mm:10,pick:80,off:0,encErr:0,cmdDeg:0,measuredDeg:0,clock:1000,en:[1,1,1],homed:1,neu:1,homing:0,song:0,enc:1,encValid:1,busy:0,trial:1,trialPeak:0,trialMoveMs:100});
const identity=(id='boot_1')=>({kind:'single-string-bowden',sketch:'guitar_robot2',protocol:1,bootId:id,resetReason:'poweron',uptimeMs:1000,slideEncoder:{present:true,magnetValid:true,referenceValid:true,commanded:10,measured:10,rawError:0,settledError:0,ageUs:1000},pressEncoder:{present:true,magnetValid:true,referenceValid:true,commanded:0,measured:0,rawError:0,settledError:0,ageUs:1000}});
const line=b=>'B '+JSON.stringify(b);
function setup(){let now=0,cancelled=0;const gate=new Gate({clock:()=>now,onInvalidate:()=>cancelled++});return{gate,advance:ms=>now+=ms,cancelled:()=>cancelled};}
function arm(g){g.consume(line(identity()));g.consume('OK bench armed boot_1');assert.equal(g.stateReceived(state()),true);}
test('unverified gate allows reads and STOP/off, refuses movement and writes',()=>{const {gate}=setup();for(const c of ['BENCH','STATE','CFG','FRETS','SONGS','PING','SYNC','STOP','ENALL 0','EN 1 0'])assert.equal(gate.allows(c),true,c);for(const c of ['HOME','GOTO 100','SET slideSpeed 1000','FPRESS 1 30','PLAY 1','ENALL 1'])assert.equal(gate.allows(c),false,c);});
test('wrong firmware and token injection never establish identity',()=>{const {gate}=setup();for(const b of [{...identity(),kind:'guitar_robot'},{...identity(),sketch:undefined},{...identity(),sketch:'guitar_robot'},{...identity(),protocol:2},{...identity(),bootId:'x\nHOME'},{...identity(),uptimeMs:null}]){assert.deepEqual(gate.consume(line(b)),{});assert.equal(gate.allows('HOME'),false);}gate.consume('B {');assert.equal(gate.identity,null);});
test('identity needs boot-bound ACK and a valid fresh STATE before motion',()=>{const {gate}=setup();assert.equal(gate.consume(line(identity())).arm,'BENCHARM boot_1');gate.consume('OK bench armed otherboot');assert.equal(gate.armed,false);gate.consume('OK bench armed boot_1');assert.equal(gate.allows('HOME'),false);assert.equal(gate.stateReceived({...state(),clock:null}),false);assert.equal(gate.stateReceived(state()),true);assert.equal(gate.allows('HOME'),true);});
test('unsafe commands get a current boot envelope while reads and STOP/off remain raw',()=>{const {gate}=setup();assert.equal(gate.encode('HOME'),null);arm(gate);for(const c of ['HOME','GOTO 10','SET slideSpeed 1000','FPRESS 1 20','PLAY 1','ENALL 1'])assert.equal(gate.encode(c),'BENCHDO boot_1 '+c);for(const c of ['BENCH','BENCHTRACE 0','STATE','CFG','STOP','ENALL 0','EN 1 0','BENCHARM boot_1'])assert.equal(gate.encode(c),c);for(const c of ['BENCHARM oldboot','BENCHDO oldboot HOME','BENCHDO boot_1 HOME','HOME\nPLAY 1'])assert.equal(gate.encode(c),null);});
test('firmware lease expiration on the same boot revokes state and requests rearm',()=>{const t=setup();arm(t.gate);const prior=t.cancelled();assert.equal(t.gate.consume(line({...identity(),armed:false})).arm,'BENCHARM boot_1');assert.equal(t.cancelled(),prior+1);assert.equal(t.gate.fresh(),false);assert.equal(t.gate.stateAt,null);assert.equal(t.gate.encode('HOME'),null);t.gate.consume('OK bench armed boot_1');assert.equal(t.gate.encode('HOME'),null);t.gate.stateReceived(state());assert.equal(t.gate.encode('HOME'),'BENCHDO boot_1 HOME');});
test('freshness independently requires recent BENCH and STATE',()=>{const t=setup();arm(t.gate);t.advance(2001);assert.equal(t.gate.allows('PRESS 1'),false);t.gate.consume(line(identity()));assert.equal(t.gate.allows('PRESS 1'),false);t.gate.stateReceived(state());assert.equal(t.gate.allows('PRESS 1'),true);});
test('READY and new boot cancel old permissions; late old ACK cannot restore them',()=>{const t=setup();arm(t.gate);const initial=t.cancelled();assert.equal(t.gate.consume('READY').query,true);assert.equal(t.gate.allows('PLAY 1'),false);assert.equal(t.cancelled(),initial+1);t.gate.consume(line(identity('boot_2')));t.gate.consume('OK bench armed boot_1');assert.equal(t.gate.armed,false);t.gate.consume('OK bench armed boot_2');t.gate.stateReceived(state());assert.equal(t.gate.allows('PLAY 1'),true);assert.equal(t.gate.consume(line(identity('boot_3'))).arm,'BENCHARM boot_3');assert.equal(t.gate.allows('PLAY 1'),false);});
test('lost ARM ACK can be retried without replaying an old motor command',()=>{const t=setup();t.gate.consume(line(identity()));assert.deepEqual(t.gate.consume(line(identity())),{});t.advance(1500);assert.equal(t.gate.consume(line(identity())).arm,'BENCHARM boot_1');assert.equal(t.gate.allows('GOTO 10'),false);});
test('unknown encoder errors remain unavailable; valid zero remains zero',()=>{assert.match(encoderText({...identity().slideEncoder,measured:null,rawError:null,settledError:null},'Slide'),/shaft measured unavailable.*raw error unavailable.*settled error unavailable/);assert.match(encoderText(identity().slideEncoder,'Slide'),/settled error 0\.000 mm/);});
test('received diagnostic history is bounded and records truncation/provenance',()=>{const g=new Gate({clock:()=>12,limit:2});for(let i=0;i<4;i++){g.consume(line(identity()));g.record({type:'test',index:i});}const r=g.report();assert.equal(r.samples.length,2);assert.equal(r.events.length,2);assert.equal(r.truncated,true);assert.equal(r.physicalValidation,false);assert.match(r.clock,/receipt/);});
test('actual page central command gate blocks writes then handshakes without movement',async()=>{
 const html=fs.readFileSync(path.join(__dirname,'../guitar_control.html'),'utf8'),source=html.match(/<script>([\s\S]*?)<\/script>/)[1];new vm.Script(source);
 const nodes=new Map(),writes=[],writeTimes=[];let now=0;const node=id=>{if(!nodes.has(id))nodes.set(id,{textContent:'',innerHTML:'',value:'',hidden:false,className:'',dataset:{},style:{},classList:{contains(){return false;}},append(){},appendChild(){}});return nodes.get(id);};
 const context=vm.createContext({console,Math,JSON,Number,String,parseFloat,isNaN,isFinite,performance:{now:()=>now},GuitarBench:{Gate,encoderText,rawEncoderText},setTimeout:(fn,ms)=>setTimeout(()=>{now+=ms;fn();},0),clearInterval(){},setInterval(){},document:{getElementById:node,activeElement:null,querySelectorAll:()=>[]},navigator:{}});
 vm.runInContext(source.slice(0,source.indexOf("jogRow('slideJog'")),context);context.write=command=>{writes.push(command.trim());if(command.trim()==='STATE')writeTimes.push(now);};const run=s=>vm.runInContext(s,context);run('writer={write:async s=>write(s)};connected=true;status=()=>{};renderCfg=()=>{};renderFrets=()=>{};renderFretPress=()=>{};renderSong=()=>{};fillSongs=()=>{};');
 assert.equal(await run("tx('GOTO 10')"),false);assert.equal(writes.length,0);
 await run("readRawEncoder('slide')");assert.deepEqual(writes.splice(0),['READENC SLIDE']);
 context.reply='E '+JSON.stringify({axis:'slide',transportOk:true,magnetValid:true,rawDeg:123,rawCount:1400});run('onLine(reply)');assert.match(node('rawSlideEncoder').textContent,/123.00°/);
 await run("readRawEncoder('press')");assert.deepEqual(writes.splice(0),['READENC PRESS']);
 context.reply='E '+JSON.stringify({axis:'press',transportOk:false,magnetValid:false,rawDeg:null,rawCount:null});run('onLine(reply)');assert.match(node('rawPressEncoder').textContent,/No I2C response/);
 await run("tx('STOP')");assert.deepEqual(writes.splice(0),['STOP']);
 context.reply=line(identity());run('onLine(reply)');await new Promise(setImmediate);assert.deepEqual(writes.splice(0),['BENCHARM boot_1']);
 context.reply='OK bench armed boot_1';run('onLine(reply)');await new Promise(setImmediate);assert.deepEqual(writes.splice(0),['CFG','FRETS','SONGS','STATE']);
 context.reply='S '+JSON.stringify(state());run('onLine(reply)');assert.equal(await run("tx('GOTO 10')"),true);assert.deepEqual(writes.splice(0),['BENCHDO boot_1 GOTO 10']);assert.equal(await run("tx('BENCHDO oldboot HOME')"),false);assert.equal(writes.length,0);
 await run('quietSlider()');await new Promise(setImmediate);assert.deepEqual(writes.splice(0),['BENCHDO boot_1 SET slideSpeed 400','BENCHDO boot_1 SET slideAccel 3000','BENCHDO boot_1 SET songRampMs 80','BENCHDO boot_1 SET songSpeedPct 100','CFG']);
 assert.equal(await run("tx('BENCH')"),true);assert.deepEqual(writes.splice(0),['BENCH']);
 await Promise.all([run("tx('STATE')"),run("tx('STATE')")]);assert.equal(writeTimes.length,3);assert.ok(writeTimes[1]-writeTimes[0]>=400);assert.ok(writeTimes[2]-writeTimes[1]>=400);writes.length=0;
 run("onLine('READY')");await new Promise(setImmediate);assert.equal(await run("tx('PLAY 1')"),false);assert.ok(!writes.some(c=>/^PLAY|^GOTO/.test(c)));assert.equal(run('lastS'),null);
 for(const removed of ['fret_test.js','press_defaults.js','motion_tests.js','song_monitor.js','fpSave','TESTPROFILE'])assert.ok(!html.includes(removed),removed);assert.ok(html.includes('performance.now()-lastStateSentAt<400'));
});

test('raw sensor reads work before arm and never encode motor commands',()=>{
 const g=new Gate();for(const axis of ['SLIDE','PRESS'])assert.equal(g.encode('READENC '+axis),'READENC '+axis);
 assert.equal(g.encode('READENC SLIDE\nHOME'),null);assert.equal(g.encode('HOME'),null);
 assert.match(rawEncoderText({axis:'slide',transportOk:true,magnetValid:true,rawDeg:0,rawCount:0}),/0.00°/);
 assert.match(rawEncoderText({axis:'press',transportOk:false,rawDeg:null}),/No I2C response/);
 assert.match(rawEncoderText({axis:'press',transportOk:true,magnetValid:false,rawDeg:10}),/magnet/);
});

test('manual pick page sends only servo commands without references or working encoders',async()=>{
 const g=new Gate();const b=identity();b.fault=true;b.slideEncoder.present=false;b.pressEncoder.present=false;b.slideEncoder.referenceValid=false;b.pressEncoder.referenceValid=false;
 g.consume(line(b));g.consume('OK bench armed boot_1');g.stateReceived({...state(),homed:0,neu:0,enc:0,encValid:0,en:[0,0,1]});
 for(const c of ['EN 2 1','JOG 2 1','PLUCK','PICKPOS 1','PICKPOS 2'])assert.equal(g.encode(c),'BENCHDO boot_1 '+c);
 const html=fs.readFileSync(path.join(__dirname,'../guitar_control.html'),'utf8');assert.match(html,/<summary>Stepper encoder diagnostics/);assert.match(html,/No Home, Neutral or encoders are needed/);
});

test('raw readings distinguish absent, weak and strong magnetic fields from transport errors',()=>{
 const base={axis:'press',transportOk:true,magnetValid:false};
 assert.match(rawEncoderText({...base,magnetDetected:false}),/not detected/);
 assert.match(rawEncoderText({...base,magnetTooWeak:true}),/too weak/);
 assert.match(rawEncoderText({...base,magnetTooStrong:true}),/too strong/);
 assert.match(rawEncoderText({...base,transportOk:false,magnetTooWeak:true}),/I²C|I2C/);
});
