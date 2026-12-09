import assert from 'node:assert/strict';
import {createRequire} from 'node:module';
const require=createRequire(import.meta.url),{profile,INITIAL_DROP,Calibrator}=require('../web/press_defaults.js');
const factor=360/(Math.PI*17);
const frets=()=>Array.from({length:12},(_,i)=>[String(i+1),String(300-i*20),(i?220:Math.round(35*factor*10)/10).toFixed(1),'nan']);
{
  const rows=profile(35*factor,17,28,frets());
  assert.equal(rows.length,12);assert.ok(Math.abs(INITIAL_DROP-6.9)<1e-9);
  assert.ok(Math.abs(rows[0].ropeMm-35)<.01);assert.ok(Math.abs(rows[11].ropeMm-28)<.01);
  for(let i=1;i<rows.length;i++){assert.ok(rows[i].deg<=rows[i-1].deg);assert.ok(Math.abs(rows[i].ropeMm-(35-7*i/11))<.01);}
  assert.equal(rows[5].photoMm,32.7);assert.equal(rows[0].photoMm,null);
  const shifted=profile(36*factor,17,29,frets());assert.ok(Math.abs(shifted[5].ropeMm-rows[5].ropeMm-1)<.02);
  const flat=profile(35*factor,17,35,frets());assert.ok(flat.every(r=>r.deg===flat[0].deg));
  for(const args of [[NaN,17,28],[0,17,1],[35*factor,0,28],[35*factor,17,36],[35*factor,17,0]])assert.throws(()=>profile(...args,frets()));
}
function fixture(options={}){
  const cfg={pressDeg:35*factor,spoolMm:17,mmPerRev:80,slidePPR:1600,pressPPR:1600,ropeFollowPct:100,maxTravelMm:330};
  const rows=frets(),commands=[];const state={homed:1,neu:1,homing:0,busy:0,song:0,fret:1,off:36*factor};
  let c;
  const send=async command=>{
    commands.push(command);queueMicrotask(()=>{
      if(command==='STATE')c.onLine('S '+JSON.stringify(state));
      else if(command==='CFG')c.onLine('CEND');else if(command==='FRETS'){
        if(options.badReadback&&commands.filter(cmd=>cmd.startsWith('FPRESS ')).length===12)rows[5][2]='100';
        c.onLine('FEND');
      }
      else if(command==='CAP pressDeg'){cfg.pressDeg=state.off;c.onLine('OK pressDeg = '+state.off.toFixed(3));}
      else if(command.startsWith('FPRESS ')){
        const [,n,d]=command.split(' ');
        if(Number(n)===options.reject){c.onLine('ERR rejected fixture depth');return;}
        rows[Number(n)-1][2]=d;
        if(Number(n)===options.disconnect){c.cancel('USB disconnected');return;}
        c.onLine('OK fret '+n+' press depth '+d+' deg');
      }else throw new Error(command);
    });return true;
  };
  c=new Calibrator({send,getState:()=>state,getConfig:k=>cfg[k],getFrets:()=>rows,connected:()=>true,blocked:()=>!!options.blocked});
  return {c,cfg,rows,state,commands};
}
{
  const f=fixture(),before=JSON.stringify(f.rows);const p=f.c.calculate(28);
  assert.deepEqual(f.commands,[]);assert.equal(JSON.stringify(f.rows),before);
  assert.equal(await f.c.apply(),true);assert.equal(f.c.lastApply.completed,true);assert.equal(f.c.lastApply.confirmed.length,12);
  assert.equal(f.commands.filter(c=>c.startsWith('FPRESS ')).length,12);
  assert.ok(f.rows.every((r,i)=>Number(r[2])===p.rows[i].deg));
  assert.ok(!f.commands.some(c=>/^(FRET|GOTO|WIND|PRESS|PLUCK|SET)(\s|$)/.test(c)));
}
{
  const f=fixture();f.c.calculate(28);assert.equal(await f.c.apply([7]),true);
  assert.equal(f.commands.filter(c=>c.startsWith('FPRESS ')).length,1);assert.equal(f.c.lastApply.confirmed[0],7);
}
{
  const f=fixture();assert.equal(await f.c.captureFirst(),true);
  assert.deepEqual(f.commands.slice(0,4),['STATE','CAP pressDeg','CFG','FPRESS 1 '+(36*factor).toFixed(1)]);
  assert.equal(f.cfg.pressDeg,f.state.off);assert.ok(Math.abs(Number(f.rows[0][2])-f.state.off)<.051);
  assert.equal(f.rows[1][2],'220.0');assert.equal(f.c.preview,null);
}
{
  const f=fixture({reject:1});assert.equal(await f.c.captureFirst(),false);
  assert.match(f.c.message,/default was saved.*not confirmed/);assert.equal(f.c.preview,null);
}
for(const state of [{fret:2},{off:0},{busy:1},{song:1},{neu:0}]){
  const f=fixture();Object.assign(f.state,state);assert.equal(await f.c.captureFirst(),false);
  assert.ok(!f.commands.some(c=>/^(CAP|FPRESS)/.test(c)));
}
{
  const f=fixture();f.c.calculate(28);f.cfg.spoolMm=18;
  assert.equal(await f.c.apply(),false);assert.match(f.c.message,/changed/);assert.ok(!f.commands.some(c=>c.startsWith('FPRESS')));
}
{
  const f=fixture();f.c.calculate(28);f.rows[5][2]='222';
  assert.equal(await f.c.apply(),false);assert.ok(!f.commands.some(c=>c.startsWith('FPRESS')));
}
{
  const f=fixture({badReadback:true});f.c.calculate(28);assert.equal(await f.c.apply(),false);
  assert.equal(f.c.lastApply.completed,false);assert.match(f.c.message,/final readback/);
}
{
  const f=fixture();f.rows[0][2]='90';assert.throws(()=>f.c.calculate(28),/Capture fret 1/);assert.equal(f.commands.length,0);
}
{
  const f=fixture();f.rows[11][1]='nan';assert.throws(()=>f.c.calculate(28),/positions/);assert.equal(f.commands.length,0);
}
for(const options of [{reject:4},{disconnect:4}]){
  const f=fixture(options);f.c.calculate(28);assert.equal(await f.c.apply(),false);
  assert.equal(f.c.lastApply.completed,false);assert.deepEqual(f.c.lastApply.confirmed,[1,2,3]);
  assert.equal(f.c.lastApply.unconfirmedFret,4);assert.ok(!f.commands.some(c=>c.startsWith('FPRESS 5 ')));
}
{
  const f=fixture({blocked:true});f.c.calculate(28);assert.equal(await f.c.apply(),false);assert.equal(f.commands.length,0);
}
console.log('PASS photo-based press estimates, nonwriting preview, first-reference capture, confirmed bulk/single saves, stale inputs, and partial-failure reporting');
