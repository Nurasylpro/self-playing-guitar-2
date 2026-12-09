import assert from 'node:assert/strict';
import {createRequire} from 'node:module';
import {spawn} from 'node:child_process';
import {once} from 'node:events';
const require=createRequire(import.meta.url),{profile,MotionRunner}=require('../web/motion_tests.js');
const exe=process.argv[2];if(!exe)throw new Error('Pass the native controller bridge executable');
const child=spawn(exe,['motion_bridge'],{stdio:['pipe','pipe','inherit']});
let buffer='',runner,state=null,cfg={},frets=[],rows=[],readyResolve;
const ready=new Promise(resolve=>readyResolve=resolve),commands=[];
child.stdout.setEncoding('utf8');child.stdout.on('data',chunk=>{buffer+=chunk;let n;while((n=buffer.indexOf('\n'))>=0){const line=buffer.slice(0,n).replace(/\r$/,'');buffer=buffer.slice(n+1);
 if(line==='READY')readyResolve();
 if(line.startsWith('S '))state=JSON.parse(line.slice(2));
 else if(line.startsWith('C ')){const r=line.slice(2).split('|');cfg[r[0]]=Number(r[3]);}
 else if(line.startsWith('F '))rows.push(line.slice(2).split('|'));
 else if(line==='FEND'){frets=rows;rows=[];}
 runner?.onLine(line);
}});
const startup=setTimeout(()=>{child.kill();throw new Error('Native bridge startup timed out');},10000);
await ready;clearTimeout(startup);
let clock=0,inject=false;
runner=new MotionRunner({connected:()=>true,getState:()=>state,getConfig:k=>cfg[k],getFrets:()=>frets,clock:()=>clock,delay:async ms=>{clock+=ms;await new Promise(resolve=>setImmediate(resolve));},send:async cmd=>{
 commands.push(cmd);
 if(inject&&cmd.startsWith('FRET ')){inject=false;queueMicrotask(()=>runner.onLine('ERR injected move failure'));return true;}
 child.stdin.write(cmd+'\n');return true;
}});
const signal=new AbortController().signal;
try{
 await runner.request('CFG',l=>l==='CEND',signal);await runner.request('FRETS',l=>l==='FEND',signal);await runner.freshState(signal);await runner.request('EN 2 0',l=>l.startsWith('OK motor 2 off'),signal);await runner.freshState(signal);assert.equal(state.en[2],0);
 const before=Object.fromEntries(['slideSpeed','slideAccel','pressSpeed','pressAccel','followSpeed','followAccel','songSpeedPct'].map(k=>[k,cfg[k]]));
 const values={slideSpeed:1100,slideAccel:6200,pressSpeed:1036.8,pressAccel:2600};
 assert.equal(profile(values).pressSpeed,1036.8);assert.equal(profile(values).songSpeedPct,100);
 const first=await runner.run(1,values,{rounds:1,holdMs:50});assert.equal(first.completed,true,first.error||first.restoreError);assert.equal(first.rows.length,5);assert.equal(first.temporaryLimitsReadback.pressSpeed,1036.8);assert.equal(first.temporaryLimitsReadback.slideSpeed,1100);assert.ok(Math.abs(first.returnErrorMm)<=2);
 assert.deepEqual(Object.fromEntries(Object.keys(before).map(k=>[k,cfg[k]])),before);
 await assert.rejects(()=>runner.apply(values),/Both tests must pass/);
 const second=await runner.run(2,values,{pressRepetitions:2,holdMs:50});assert.equal(second.completed,true,second.error||second.restoreError);assert.equal(second.rows.length,15);
 assert.deepEqual(Object.fromEntries(Object.keys(before).map(k=>[k,cfg[k]])),before);
 assert.equal(runner.canApply({...values,pressSpeed:1244.16}),false);
 assert.ok(!commands.some(c=>/^PLUCK|^SET /.test(c)));assert.ok(!commands.includes('MOTIONAPPLY'));
 assert.equal(await runner.apply(values),true);assert.equal(cfg.slideSpeed,1100);assert.equal(cfg.pressSpeed,1036.8);assert.equal(cfg.pressAccel,2600);assert.equal(cfg.songSpeedPct,100);
 inject=true;const failed=await runner.run(1,{...values,pressSpeed:1244.16},{holdMs:50});assert.equal(failed.completed,false);assert.match(failed.error,/injected/);
 await runner.freshState(signal);assert.equal(state.trial,0);assert.equal(cfg.pressSpeed,1036.8);
 assert.equal(runner.pending,null);assert.equal(runner.running,false);
 console.log('PASS browser runner + actual firmware: coupled travel/home check, loaded taps 1/5/12, temporary limits, matching-test Apply, no plucking/microphone, failure restoration');
}finally{child.stdin.end();await once(child,'exit');}
