'use strict';
const {test}=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const vm=require('node:vm');
const {createRequire}=require('node:module');

// Reuse the artifact's DOM fixture, instrumenting only its canvas stub and media
// preference. The real unmodified app.js is mounted and executes each render.
const artifactTests=path.resolve(__dirname,'../prototype/tests');
const fixtureFile=path.join(artifactTests,'dom.test.cjs');
let fixtureSource=fs.readFileSync(fixtureFile,'utf8').split("\ntest('")[0];
fixtureSource=fixtureSource.replace('  const context2d=new Proxy({},',
  '  const rectangles=[]; const context2d=new Proxy({fillRect(...args){rectangles.push(args);}},');
fixtureSource=fixtureSource.replace('devicePixelRatio:1,',
  "devicePixelRatio:1,matchMedia:()=>({matches:true}),");
fixtureSource=fixtureSource.replace('return {root:sandbox,elements,',
  'return {root:sandbox,elements,rectangles,');
const fixtureModule={exports:{}};
vm.runInNewContext(fixtureSource+'\nmodule.exports=mount;',{
  require:createRequire(fixtureFile),__dirname:artifactTests,module:fixtureModule,
  console,Blob,URL
},{filename:'instrumented-review-dom-fixture.cjs'});

test('reduced-motion defaults to fixed canvas notes/timelines while seek moves time',async()=>{
  const t=fixtureModule.exports('index.html','app.js');
  assert.equal(t.elements.viewMode.value,'static');
  const before=JSON.stringify(t.rectangles);
  assert.ok(t.rectangles.length>20,'canvas positions must actually be recorded');
  t.rectangles.length=0;
  await t.event('seek','input','3000');
  assert.equal(t.root.TwoStringApp.getState().now,3000);
  assert.equal(JSON.stringify(t.rectangles),before,'static note/timeline rectangles must stay fixed');
  assert.match(t.elements.motionCaption.textContent,/Fixed notes/);
  // Positive instrumentation control: opting into falling notes really changes
  // their coordinates on seek. The test cannot pass by ignoring canvas renders.
  await t.event('viewMode','change','falling');
  t.rectangles.length=0;t.root.TwoStringApp.render();
  const fallingBefore=JSON.stringify(t.rectangles);
  t.rectangles.length=0;await t.event('seek','input','6000');
  assert.notEqual(JSON.stringify(t.rectangles),fallingBefore);
  assert.equal(t.micCalls,0);
});
