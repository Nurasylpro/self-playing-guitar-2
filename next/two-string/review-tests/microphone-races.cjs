'use strict';
const {test}=require('node:test');
const assert=require('node:assert/strict');
const {Inspector}=require('../prototype/microphone.js');
const deferred=()=>{let resolve;const promise=new Promise(r=>resolve=r);return{promise,resolve};};
function setup(){
  const pendingClose=deferred();let contextCount=0;const tracks=[];let tick;
  class Audio {
    constructor(){this.number=++contextCount;this.state='suspended';this.sampleRate=48000;}
    async resume(){this.state='running';}
    async close(){if(this.number===1)await pendingClose.promise;this.state='closed';}
    createMediaStreamSource(){return{connect(){},disconnect(){}};}
    createAnalyser(){return{fftSize:2048,frequencyBinCount:1024,getFloatTimeDomainData(x){x.fill(.1);},getByteFrequencyData(x){x.fill(0);}};}
  }
  const env={AudioContext:Audio,navigator:{mediaDevices:{async getUserMedia(){
    const track={label:'test',readyState:'live',enabled:true,muted:false,stop(){this.readyState='ended';},getSettings(){return{};}};
    tracks.push(track);return{getAudioTracks:()=>[track],getTracks:()=>[track]};
  }}},performance:{now:()=>1000},setTimeout:()=>1,clearTimeout(){},setInterval(fn){tick=fn;return 1;},clearInterval(){tick=null;}};
  const inspector=new Inspector({env});return{inspector,pendingClose,tracks,tick:()=>tick?.()};
}
test('a slow older Disable cannot publish off over a new live capture',async()=>{
  const t=setup();await t.inspector.enable();
  const oldDisable=t.inspector.disable();
  await t.inspector.enable();t.tick();
  assert.equal(t.inspector.state.status,'live');
  t.pendingClose.resolve();await oldDisable;
  assert.equal(t.tracks[1].readyState,'live');
  assert.equal(t.inspector.state.status,'live');
  await t.inspector.disable();
});
test('a slow older failure cannot publish error over a new live capture',async()=>{
  const t=setup();await t.inspector.enable();
  const oldFailure=t.inspector.fail('old device ended',t.inspector.generation);
  await t.inspector.enable();t.tick();
  assert.equal(t.inspector.state.status,'live');
  t.pendingClose.resolve();await oldFailure;
  assert.equal(t.tracks[1].readyState,'live');
  assert.equal(t.inspector.state.status,'live');
  await t.inspector.disable();
});
