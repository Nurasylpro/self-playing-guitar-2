import assert from 'node:assert/strict';
import {createRequire} from 'node:module';
const require=createRequire(import.meta.url);
const {OnsetDetector}=require('../web/fret_test.js');
const {analyse,csv,Monitor}=require('../web/song_monitor.js');
{
  const d=new OnsetDetector();assert.equal(d.push(.001,0),null);assert.ok(d.push(.05,100));
  assert.equal(d.push(.06,105),null);assert.equal(d.push(.2,130),null);d.push(.001,230);assert.ok(d.push(.05,250));
  assert.equal(d.push(.8,200),null); // overlapping analyser data must not duplicate onsets
}
{
  const report={sync:{boardMs:1000,hostMs:5000,uncertaintyMs:1},notes:[],onsets:[],events:[],encoder:[],completed:true};
  for(let i=0;i<5;++i){const t=1100+i*500;report.notes.push({index:i,fret:i,scheduledMs:t,actualMs:t+2,firmwareLateMs:2,encoderPeak:i});
    report.events.push({type:'phase',index:i,phase:'ready',boardMs:t-50});if(i!==4)report.onsets.push({t:t+4000+82+(i===2?20:0)});}
  analyse(report);assert.equal(report.baselineAcousticDelayMs,80);assert.equal(report.notes[2].extraAcousticDelayMs,20);
  assert.equal(report.notes[4].result,'NO CLEAR ONSET');assert.equal(report.notes[0].preparationMarginMs,50);
  assert.equal(report.summary.matched,4);assert.equal(report.summary.maxBoardLateMs,2);assert.ok(csv(report).includes('includes input/servo latency'));
  assert.equal(csv(report).split('\r\n').length,6);
}
{
  const report={sync:{boardMs:4294967200,hostMs:1000},notes:[{index:0,fret:1,scheduledMs:5,actualMs:7,firmwareLateMs:2}],onsets:[{t:1183}],events:[],encoder:[]};
  analyse(report);assert.equal(report.notes[0].commandHostMs,1103);assert.equal(report.notes[0].acousticDelayMs,80);
}
{
  // Microphone latency can exceed a fast note interval. Do not shift sounds onto later notes.
  const spacing=[120,120,120,540,120,120,600,120,120,120],report={sync:{boardMs:0,hostMs:0},notes:[],onsets:[],events:[],encoder:[]};
  let t=1000;for(let i=0;i<spacing.length;++i){report.notes.push({index:i,fret:0,scheduledMs:t,actualMs:t,firmwareLateMs:0});report.onsets.push({t:t+142+(i%3-1)*8});t+=spacing[i];}
  analyse(report);assert.equal(report.summary.matched,spacing.length);assert.ok(Math.abs(report.baselineAcousticDelayMs-142)<9);
  for(const n of report.notes)assert.ok(n.acousticDelayMs>=134&&n.acousticDelayMs<=150);
}
function fixture(settings={}){
  let time=10000,syncs=0;const commands=[];
  const state={rhythm:2,homed:1,neu:1,homing:0,song:0,busy:0,en:[1,1,1],enc:1,encValid:1,encErr:0,clock:6000,idx:0};
  const mic={ready:true,collect:async()=>settings.silent?[]:Array.from({length:10},()=>({rms:.001}))};
  let monitor;
  const emit=line=>monitor.onLine(line);
  const send=async cmd=>{commands.push(cmd);queueMicrotask(()=>{
    if(cmd==='PING')emit('OK pong');else if(cmd==='CFG')emit('CEND');
    else if(cmd==='STATE')emit('S '+JSON.stringify(state));
    else if(cmd==='SYNC'){const rtt=[10,6,2,8,4][syncs++];time+=rtt;emit('K '+(time-4000-rtt/2));}
    else if(cmd.startsWith('PLAN '))emit('R 9|120|120|72.4|3|232|200|120|A|3|600|24000|80|smooth cruise');
    else if(cmd.startsWith('PLAY ')){emit('R 9|120|120|72.4|3|232|200|120|A|3|600|24000|80|smooth cruise');state.song=9;emit('OK playing Happy Birthday at base 120 bpm');}
    else if(cmd==='STOP'){state.song=0;emit('OK stopped');}else throw new Error(cmd);
  });return true;};
  monitor=new Monitor({send,mic,connected:()=>true,getState:()=>state,getConfig:()=>1,getFrets:()=>[],clock:()=>time});
  return {monitor,commands,mic,state,emit};
}
{
  const f=fixture();await f.monitor.start(9,120);assert.equal(f.monitor.running,true);assert.equal(f.monitor.report.plan.effective,120);
  assert.equal(f.monitor.report.plan.mode,'adaptive');assert.equal(f.monitor.report.plan.plannedGaps,3);
  assert.equal(f.monitor.report.settings.songProfile,1);
  assert.equal(f.monitor.report.sync.uncertaintyMs,1);
  f.emit('T 0|ready|6950|7000');f.emit('N 0|0|2|7000|7002|3.2|700|500|350');
  f.monitor.onFrame({t:11082,rms:.1,fastRms:.1,hz:329.63,confidence:.99,clip:0,onsets:[{t:11082,rms:.1}]});
  f.emit('E 10|12.5|slide|1|7100');f.emit('DONE 9|2|12.5|9000');
  await new Promise(resolve=>setTimeout(resolve,350));assert.equal(f.monitor.running,false);assert.equal(f.monitor.report.completed,true);
  assert.equal(f.monitor.report.notes[0].result,'ON PLAN · ADDED GAP');assert.equal(f.monitor.report.summary.matched,1);
  assert.equal(f.monitor.report.notes[0].extraGapMs,200);assert.equal(f.monitor.report.notes[0].holdTargetMs,350);
  assert.match(csv(f.monitor.report),/Planned gap after ms/);
  assert.equal(f.monitor.report.events.find(e=>e.type==='encoder alert').errorDeg,12.5);
  assert.ok(!f.commands.some(c=>/^(SET|FPRESS|SAVEFRET|CAP|WIND|NEUTRAL)/.test(c)));
}
{
  const f=fixture();await f.monitor.start(9,120);f.emit('DFAULT 3|release|8100|shaft mismatch');
  await new Promise(resolve=>setTimeout(resolve,5));assert.equal(f.monitor.report.completed,false);assert.equal(f.monitor.report.fault.phase,'release');assert.equal(f.monitor.running,false);
}
{
  const f=fixture();await f.monitor.start(9,120);
  f.emit('E 30|57.1|press|3|8000');f.emit('E 0|2.1|press|3|8040');
  assert.ok(f.monitor.report.events.some(e=>e.type==='encoder recovery'));
  f.emit('DFENC 70.1|200.0|129.9|1|press|3|8200|60|100');
  f.emit('DFAULT 3|press|8200|moving encoder limit');await new Promise(resolve=>setTimeout(resolve,5));
  assert.equal(f.monitor.report.encoderFault.limitDeg,60);assert.equal(f.monitor.report.encoderFault.requiredDurationMs,100);
  assert.equal(f.monitor.report.encoderFault.moving,true);assert.equal(f.monitor.report.summary.maxEncoderErrorDeg,70.1);
}
{
  const f=fixture({silent:true});await f.monitor.start(9,120);assert.equal(f.monitor.running,false);assert.match(f.monitor.report.error,/No microphone samples/);assert.ok(!f.commands.some(c=>c.startsWith('PLAY ')));
}
{
  const f=fixture();f.state.rhythm=0;await f.monitor.start(9,120);assert.equal(f.monitor.running,false);assert.match(f.monitor.report.error,/Upload/);assert.ok(!f.commands.some(c=>c.startsWith('PLAY ')));
}
{
  const f=fixture();await f.monitor.start(9,120);f.monitor.cancel('USB disconnected',false);assert.equal(f.monitor.running,false);assert.equal(f.monitor.report.completed,false);assert.equal(f.monitor.report.error,'USB disconnected');
}
console.log('PASS microphone onsets, board/acoustic timing separation, clock wrap, logging, faults, and calibration protection');
