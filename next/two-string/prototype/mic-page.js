(function(root){
  'use strict';
  const $=id=>document.getElementById(id);let latest=null;
  function plot(id,values,spectrum){
    const c=$(id),rect=c.getBoundingClientRect(),w=Math.max(300,rect.width),h=rect.height||220,dpr=Math.min(root.devicePixelRatio||1,2);
    if(c.width!==Math.round(w*dpr))c.width=Math.round(w*dpr);if(c.height!==Math.round(h*dpr))c.height=Math.round(h*dpr);
    const g=c.getContext('2d');if(!g)return;g.setTransform(dpr,0,0,dpr,0,0);g.clearRect(0,0,w,h);
    g.strokeStyle='#2b3b50';g.lineWidth=1;g.beginPath();g.moveTo(0,h/2);g.lineTo(w,h/2);g.stroke();
    g.fillStyle='#91a7c2';g.font='12px Segoe UI';
    if(!values?.length){g.fillText('No live sample window',14,25);return;}
    g.strokeStyle=spectrum?'#aab7ff':'#83d9c4';g.lineWidth=1.5;g.beginPath();
    for(let i=0;i<values.length;i++){const x=i/(values.length-1)*w,y=spectrum?h-25-values[i]/255*(h-45):h/2-Math.max(-1,Math.min(1,values[i]))*(h/2-18);if(i===0)g.moveTo(x,y);else g.lineTo(x,y);}g.stroke();
    if(spectrum){g.fillText('0 Hz',10,h-7);g.textAlign='right';g.fillText(((latest?.settings.sampleRate||0)/2000).toFixed(1)+' kHz',w-10,h-7);g.textAlign='left';}
  }
  function age(){
    if(!latest)return;const ms=latest.lastSampleMs==null?null:root.performance.now()-latest.lastSampleMs;$('sampleAge').textContent=ms==null?'—':Math.max(0,Math.round(ms))+' ms';
    if(latest.status==='live'&&ms>500){$('captureStatus').className='capture-status waiting';$('captureStatus').textContent='Sample-window reads are stale. No current signal claim.';$('signalStatus').textContent='Stale input';}
  }
  function render(s){
    latest=s;$('captureStatus').className='capture-status '+s.status;$('captureStatus').textContent=s.message;
    const live=s.status==='live'&&s.frames>0;
    $('enableMic').disabled=['requesting','waiting','live','muted'].includes(s.status);
    $('signalStatus').textContent=live?(s.rms<.0001?'Capture live · silence / very quiet':s.windowClips?'Capture live · clipping':'Actual input energy'):s.status==='error'?'Capture failed':s.status==='muted'?'Muted / suspended':s.status==='requesting'?'Permission pending':'No live sample window';
    $('signalStatus').className='tag'+(s.status==='error'?' error':live&&s.rms>=.0001&&!s.windowClips?'':' warning');
    $('rms').textContent=live?(s.rms>0?Math.max(-120,20*Math.log10(s.rms)).toFixed(1):'−∞'):'—';
    $('peak').textContent=live?s.peak.toFixed(3):'—';$('frames').textContent=String(s.frames);$('clips').textContent=String(s.clipCount);
    $('sampleProof').textContent=s.frames?s.samples.toLocaleString()+' window values inspected across '+s.frames+' reads. Windows overlap; this is not a unique ADC sample count.':'No sample windows have been read.';
    $('device').textContent=s.device;$('trackState').textContent=s.status==='off'?'Off':(s.contextState||'Not running')+' context / '+(s.trackState||'no live')+' track'+(s.trackMuted?' / muted':'');
    $('sampleRate').textContent=s.settings.sampleRate?s.settings.sampleRate.toLocaleString()+' Hz':'—';$('channels').textContent=s.settings.channelCount==null?'Not reported':String(s.settings.channelCount);
    $('inputSettings').textContent=Object.keys(s.settings).length?['echoCancellation','noiseSuppression','autoGainControl'].map(k=>k+': '+(s.settings[k]==null?'not reported':String(s.settings[k]))).join(' · '):'—';
    plot('waveform',live?s.waveform:[],false);plot('spectrum',live?s.spectrum:[],true);age();
  }
  const inspector=new root.TwoStringMicrophone.Inspector({onUpdate:render});
  $('enableMic').addEventListener('click',()=>inspector.enable());$('disableMic').addEventListener('click',()=>inspector.disable());
  const ageTimer=root.setInterval(age,250);
  root.addEventListener('resize',()=>render(inspector.state));root.addEventListener('pagehide',()=>{root.clearInterval(ageTimer);inspector.disable();});
  root.TwoStringSignalInspector=inspector;render(inspector.state);
})(globalThis);
