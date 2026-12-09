// User-reviewed press estimates. Only explicit Capture / Apply actions write calibration.
(function(root){
  'use strict';
  const api=root.GuitarFretTest||(typeof require==='function'?require('./fret_test.js'):null);
  const PHOTO={firstApproxMm:35.7,rows:[[6,32.7],[7,31.8],[8,30.8],[9,29.7],[10,29.8],[11,27.8],[12,28.8]]};
  const INITIAL_DROP=PHOTO.firstApproxMm-PHOTO.rows.at(-1)[1];
  const KEYS=['pressDeg','spoolMm','mmPerRev','slidePPR','pressPPR','ropeFollowPct','maxTravelMm'];
  const EXPORT_KEYS=[...KEYS,'slideSpeed','pressSpeed','slideAccel','pressAccel','followSpeed','followAccel','settleMs','pickFast','pickPos1','pickPos2','pickSpeed','songSpeedPct','songRampMs','songHoldMs','songGatePct','songSpacing','encMoveDeg','encMoveMs'];
  function snapshot(P,frets){return JSON.stringify({settings:KEYS.map(k=>[k,P(k)]),frets:frets.map(r=>r.slice(0,4))});}
  function profile(firstDeg,spoolMm,endMm,frets){
    if(!(Number.isFinite(firstDeg)&&firstDeg>0&&firstDeg<=3600&&Number.isFinite(spoolMm)&&spoolMm>0))throw new Error('Capture a positive fret-1 default and load the spool diameter first');
    const factor=360/(Math.PI*spoolMm),firstMm=firstDeg/factor;
    if(!(Number.isFinite(endMm)&&endMm>0&&endMm<=firstMm))throw new Error('Fret 12 must be positive and no greater than the fret-1 reference');
    const byNumber=new Map(frets.map(r=>[Number(r[0]),r]));
    return Array.from({length:12},(_,i)=>{
      const n=i+1,old=byNumber.get(n),mm=firstMm+(endMm-firstMm)*(n-1)/11;
      const deg=Math.round(mm*factor*10)/10;
      if(!(deg>0&&deg<=3600))throw new Error('An estimated depth is outside the firmware limits');
      return {fret:n,positionMm:old?Number.parseFloat(old[1]):NaN,previousDeg:old?Number.parseFloat(old[2]):NaN,
        deg,ropeMm:deg/factor,photoMm:PHOTO.rows.find(r=>r[0]===n)?.[1]??null};
    });
  }
  class Calibrator extends api.Runner{
    constructor(options){super(options);this.blocked=options.blocked||(()=>false);this.preview=null;this.lastApply=null;this.message='Capture fret 1, calculate the estimates, then review and Apply.';}
    calculate(endMm){
      if(this.running)throw new Error('Wait for calibration saving to finish');
      const rows=profile(this.getConfig('pressDeg'),this.getConfig('spoolMm'),endMm,this.getFrets());
      if(!Number.isFinite(rows[0].previousDeg)||Math.abs(rows[0].previousDeg-this.getConfig('pressDeg'))>.11)throw new Error('Capture fret 1 as the default first; its saved depth must match the reference');
      const max=this.getConfig('maxTravelMm');
      if(rows.some(r=>!(Number.isFinite(r.positionMm)&&r.positionMm>=0&&r.positionMm<=max)))throw new Error('Save valid carriage positions for all 12 frets first');
      this.preview={version:1,createdAt:new Date().toISOString(),method:'Linear in fret number; endpoints manually calibrated/estimated',
        firstDeg:this.getConfig('pressDeg'),spoolMm:this.getConfig('spoolMm'),endMm,photo:PHOTO,
        signature:snapshot(this.getConfig,this.getFrets()),rows};
      this.notify('Calculated 12 estimates. No guitar values changed. Apply replaces saved press depths; no motors move.');return this.preview;
    }
    async operation(action){
      if(this.running)return false;
      try{
        if(!this.connected())throw new Error('Connect USB first');
        if(this.blocked())throw new Error('Stop playback and microphone tests before saving calibration');
        this.running=true;this.abort=new AbortController();this.update(this);
        const signal=this.abort.signal,s=await this.freshState(signal);
        if(!s.homed||!s.neu||s.homing||s.busy||s.song)throw new Error('Home and Set Neutral, then wait until movement and playback finish');
        await action(signal,s);return true;
      }catch(e){this.notify(e.message);return false;}
      finally{this.running=false;this.update(this);}
    }
    async captureFirst(){
      return this.operation(async(signal,s)=>{
        if(s.fret!==1||!(s.off>0))throw new Error('Go to fret 1, adjust its press depth, and wait before capturing the default');
        this.notify('Saving the completed fret-1 depth as the default…');
        const reply=await this.request('CAP pressDeg',line=>line.startsWith('OK pressDeg = '),signal);
        const depth=Number(reply.slice('OK pressDeg = '.length));
        if(!(depth>0&&depth<=3600))throw new Error('The board returned an invalid default depth');
        this.preview=null;
        try{
          await this.request('CFG',line=>line==='CEND',signal);
          await this.request('FPRESS 1 '+depth.toFixed(1),line=>line.startsWith('OK fret 1 press depth '),signal);
          await this.request('FRETS',line=>line==='FEND',signal);
        }catch(e){throw new Error('The default was saved, but fret 1 is not confirmed. Reload the settings and fret table before continuing. '+e.message);}
        this.notify('Saved fret 1 and the default. Calculate a new preview before applying it to other frets.');
      });
    }
    async apply(numbers=null){
      const plan=this.preview;
      if(!plan){this.notify('Calculate and review the estimates first');return false;}
      const selected=numbers||plan.rows.map(r=>r.fret);
      if(!selected.length||selected.some(n=>!Number.isInteger(n)||n<1||n>12)){this.notify('Invalid fret selection');return false;}
      return this.operation(async(signal)=>{
        await this.request('CFG',line=>line==='CEND',signal);await this.request('FRETS',line=>line==='FEND',signal);
        if(plan.signature!==snapshot(this.getConfig,this.getFrets()))throw new Error('Settings or saved fret values changed. Calculate and review again before Apply.');
        this.lastApply={startedAt:new Date().toISOString(),plan,confirmed:[],unconfirmedFret:null,completed:false};
        try{
          for(const n of selected){
            const row=plan.rows[n-1];this.lastApply.unconfirmedFret=n;
            this.notify('Saving fret '+n+' ('+(this.lastApply.confirmed.length+1)+'/'+selected.length+')…');
            const reply=await this.request('FPRESS '+n+' '+row.deg.toFixed(1),line=>line.startsWith('OK fret '+n+' press depth '),signal);
            const actual=Number(reply.match(/press depth ([-\d.]+) deg/)?.[1]);
            if(!Number.isFinite(actual)||Math.abs(actual-row.deg)>.051)throw new Error('Saved depth acknowledgement did not match fret '+n);
            this.lastApply.confirmed.push(n);this.lastApply.unconfirmedFret=null;
          }
          await this.request('FRETS',line=>line==='FEND',signal);
          const actual=new Map(this.getFrets().map(r=>[Number(r[0]),Number.parseFloat(r[2])]));
          if(selected.some(n=>Math.abs(actual.get(n)-plan.rows[n-1].deg)>.051||!Number.isFinite(actual.get(n))))throw new Error('Saved depths did not match the final readback');
          this.lastApply.completed=true;this.preview=null;this.notify('Applied and verified '+selected.length+' press depths. Test each fret and save individual corrections.');
        }catch(e){this.lastApply.error=e.message;throw new Error(e.message+' '+this.lastApply.confirmed.length+'/'+selected.length+' saves confirmed.'+(this.lastApply.unconfirmedFret?' Fret '+this.lastApply.unconfirmedFret+' is unconfirmed; reload the fret table before continuing.':''));}
      });
    }
    cancel(reason='Calibration saving stopped'){
      if(this.running){this.abort.abort(new Error(reason));this.notify(reason);}
    }
  }
  function attach(options){
    const $=options.$;let lastReference='',drop=INITIAL_DROP;
    try{const saved=JSON.parse(root.localStorage?.getItem('guitar.pressEstimate.v1')||'null');if(saved&&Number.isFinite(saved.drop)&&saved.drop>=0&&saved.drop<500)drop=saved.drop;}catch{}
    const runner=new Calibrator({...options,update:render});
    function rowsNow(){return profile(options.getConfig('pressDeg'),options.getConfig('spoolMm'),Number.parseFloat($('pdEnd').value),options.getFrets());}
    function render(){
      $('pdStatus').textContent=runner.message;$('pdCalculate').disabled=runner.running;
      $('pdApply').disabled=runner.running||!runner.preview;$('pdExport').disabled=!runner.preview&&!runner.lastApply;
      $('pdEnd').disabled=runner.running;
      $('pdPreview').textContent='';
      if(runner.preview){
        const table=document.createElement('table'),head=document.createElement('tr');
        for(const label of ['Fret','Saved depth °','Estimated depth °','Estimated rope mm','Earlier photo mm']){const th=document.createElement('th');th.textContent=label;head.appendChild(th);}table.appendChild(head);
        for(const row of runner.preview.rows){const tr=document.createElement('tr');for(const value of [row.fret,Number.isFinite(row.previousDeg)?row.previousDeg.toFixed(1):'Default',row.deg.toFixed(1),row.ropeMm.toFixed(2),row.photoMm===null?'—':row.photoMm.toFixed(1)]){const td=document.createElement('td');td.textContent=String(value);tr.appendChild(td);}table.appendChild(tr);}
        $('pdPreview').appendChild(table);
      }
      options.onUpdate?.();
    }
    function refresh(){
      const P=options.getConfig,reference=P('pressDeg')+'|'+P('spoolMm');
      if(reference!==lastReference){
        lastReference=reference;const first=P('pressDeg')*Math.PI*P('spoolMm')/360;
        $('pdReference').textContent=Number.isFinite(first)?'Saved default / fret-1 reference: '+first.toFixed(2)+' mm ('+P('pressDeg').toFixed(1)+'°). Capture fret 1 to update it.':'Connect USB to load the saved reference.';
        $('pdEnd').value=Number.isFinite(first)&&first>drop?(first-drop).toFixed(2):'';
      }
      if(runner.preview&&runner.preview.signature!==snapshot(P,options.getFrets()))runner.preview=null;
      render();
    }
    function calculate(){try{const p=runner.calculate(Number.parseFloat($('pdEnd').value));drop=p.firstDeg*Math.PI*p.spoolMm/360-p.endMm;try{root.localStorage?.setItem('guitar.pressEstimate.v1',JSON.stringify({drop}));}catch{}return p;}catch(e){runner.preview=null;runner.notify(e.message);return null;}}
    $('pdCalculate').onclick=()=>{calculate();options.onUpdate?.();};$('pdApply').onclick=()=>runner.apply();
    $('pdEnd').oninput=()=>{runner.preview=null;runner.notify('Target changed. Calculate a fresh preview before Apply.');options.onUpdate?.();};
    $('pdExport').onclick=()=>{const data={exportedAt:new Date().toISOString(),preview:runner.preview,lastApply:runner.lastApply,
      currentSettings:Object.fromEntries(EXPORT_KEYS.map(k=>[k,options.getConfig(k)])),currentFrets:options.getFrets().map(r=>({fret:Number(r[0]),positionMm:Number.parseFloat(r[1]),depthDeg:Number.parseFloat(r[2]),ropeMm:Number.parseFloat(r[2])*Math.PI*options.getConfig('spoolMm')/360}))},
      url=URL.createObjectURL(new Blob([JSON.stringify(data,null,2)],{type:'application/json'})),a=document.createElement('a');a.href=url;a.download='guitar-press-estimate.json';a.click();setTimeout(()=>URL.revokeObjectURL(url),1000);};
    refresh();
    return {runner,get running(){return runner.running;},refresh,onLine:line=>runner.onLine(line),cancel:message=>runner.cancel(message),captureFirst:()=>runner.captureFirst(),
      estimate(n){try{const rows=rowsNow();return Number.isFinite(rows[0].previousDeg)&&Math.abs(rows[0].previousDeg-options.getConfig('pressDeg'))<=.11?rows[n-1]:null;}catch{return null;}},
      async applyOne(n){if(!calculate())return false;return runner.apply([n]);}};
  }
  const exported={PHOTO,INITIAL_DROP,profile,Calibrator,attach};root.GuitarPressDefaults=exported;if(typeof module!=='undefined'&&module.exports)module.exports=exported;
})(globalThis);
