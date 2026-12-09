// Isolated one-string bench identity, freshness and received-telemetry contract.
(function(root){'use strict';
const SAFE=/^(BENCH|STATE|CFG|FRETS|SONGS|PING|SYNC|STOP)(?:\s.*)?$|^BENCHTRACE(?:\s+[0-9]+)?$/;
const OFF=/^(ENALL\s+0|EN\s+[012]\s+0)$/;
const finite=Number.isFinite;
class Gate{
 constructor(options={}){this.clock=options.clock||(()=>performance.now());this.onInvalidate=()=>{};this.limit=options.limit||5000;this.trace=[];this.events=[];this.truncated=false;this.generation=0;this.invalidate('Connect the dedicated one-string bench firmware.');this.onInvalidate=options.onInvalidate||(()=>{});}
 invalidate(reason){this.generation++;this.identity=null;this.armed=false;this.stateAt=null;this.benchAt=null;this.lastArmAt=-Infinity;this.reason=reason;this.onInvalidate(reason);}
 record(event){if(this.events.length>=this.limit){this.events.shift();this.truncated=true;}this.events.push({hostMs:this.clock(),...event});}
 consume(line){
  if(line==='READY'){this.invalidate('ESP32 restarted; references and test results must be re-established.');this.record({type:'restart'});return {query:true};}
  if(line.startsWith('B ')){
   let b;try{b=JSON.parse(line.slice(2));}catch{this.invalidate('Malformed bench identity.');return{};}
   if(b.kind!=='single-string-bench'||b.protocol!==1||typeof b.bootId!=='string'||!/^[A-Za-z0-9_-]{1,64}$/.test(b.bootId)||!finite(b.uptimeMs)||b.uptimeMs<0){this.invalidate('Wrong or unsupported firmware. Upload the separate one-string bench sketch.');return{};}
   const changed=this.identity&&this.identity.bootId!==b.bootId;
   if(changed)this.invalidate('ESP32 boot identity changed; the previous run was cancelled.');
   if(this.armed&&b.armed===false)this.invalidate('Bench session expired; the previous run was cancelled.');
   const first=!this.identity;this.identity=b;this.benchAt=this.clock();this.reason=this.armed?'Bench firmware verified.':'Bench identified; waiting for session acknowledgement.';
   if(this.trace.length>=this.limit){this.trace.shift();this.truncated=true;}this.trace.push({hostMs:this.benchAt,board:b});
   if(!this.armed&&(first||this.clock()-this.lastArmAt>=1500)){this.lastArmAt=this.clock();return {arm:'BENCHARM '+b.bootId};}return{};
  }
  if(this.identity&&line==='OK bench armed '+this.identity.bootId){if(this.armed)return{};this.armed=true;this.reason='Bench session verified; waiting for fresh state.';return {configured:true};}
  return{};
 }
 stateReceived(s){if(!this.armed||!s||!Array.isArray(s.en)||s.en.length!==3||!s.en.every(v=>v===0||v===1)||!['mm','pick','off','encErr','cmdDeg','measuredDeg','clock'].every(k=>finite(s[k])))return false;this.stateAt=this.clock();this.reason='Bench firmware and current state verified.';return true;}
 fresh(){const n=this.clock();return !!(this.identity&&this.armed&&this.stateAt!==null&&this.benchAt!==null&&n-this.stateAt>=0&&n-this.stateAt<=2000&&n-this.benchAt>=0&&n-this.benchAt<=2000);}
 allows(command){const raw=String(command),c=raw.trim().toUpperCase();if(!c||/[\r\n\0]/.test(raw)||/^BENCHDO(?:\s|$)/.test(c))return false;if(SAFE.test(c)||OFF.test(c))return true;if(/^BENCHARM\s+/.test(c))return !!this.identity&&raw.trim()==='BENCHARM '+this.identity.bootId;return this.fresh();}
 encode(command){const raw=String(command).trim();if(!this.allows(raw))return null;const c=raw.toUpperCase();if(SAFE.test(c)||OFF.test(c)||/^BENCHARM\s+/.test(c))return raw;return 'BENCHDO '+this.identity.bootId+' '+raw;}
 report(){return {schema:1,kind:'single-string-bench-received-diagnostics',exportedAt:new Date().toISOString(),identity:this.identity,clock:'host receipt milliseconds; each board record declares its own clock',samples:this.trace.slice(),events:this.events.slice(),truncated:this.truncated,physicalValidation:false};}
}
function encoderText(e,axis){
 if(!e||typeof e!=='object')return axis+': unavailable';
 const unit=axis==='Slide'?' mm':'°',number=v=>finite(v)?v.toFixed(3)+unit:'unavailable';
 return axis+': '+(!e.present?'no sensor response':!e.magnetValid?'invalid magnet':!e.referenceValid?'reference not established':'reference valid')+' · commanded '+number(e.commanded)+' · shaft measured '+number(e.measured)+' · raw error '+number(e.rawError)+' · settled error '+number(e.settledError)+(finite(e.ageUs)?' · sample age '+(e.ageUs/1000).toFixed(1)+' ms':'')+(e.validReason?' · '+String(e.validReason):'');
}
const api={Gate,encoderText};root.GuitarBench=api;if(typeof module!=='undefined'&&module.exports)module.exports=api;
})(globalThis);
