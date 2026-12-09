(function(root){
  'use strict';
  const S=root.TwoStringScore,$=id=>document.getElementById(id);
  const colors={s1:'#83d9c4',s2:'#aab7ff',invalid:'#ff9da6',release:'#e5a1a8',travel:'#758caa',press:'#d4a3ff',settle:'#d4a3ff',pick:'#ffc777',hold:'#83d9c4'};
  let project=S.demo(),result=null,now=0,playing=false,lastFrame=null,raf=null,evidence=null;
  let noteElements=[],fretElements={};
  const format=(v,digits=0)=>v==null?'—':Number(v).toFixed(digits);
  const seconds=v=>(v/1000).toFixed(2)+' s';
  const clock=v=>Math.floor(v/60000)+':'+String(Math.floor(v/1000)%60).padStart(2,'0')+'.'+Math.floor(v%1000/100);
  const el=(tag,value,className)=>{const e=document.createElement(tag);if(value!=null)e.textContent=value;if(className)e.className=className;return e;};
  function pause(){playing=false;lastFrame=null;if(raf!=null)root.cancelAnimationFrame(raf);raf=null;$('play').textContent='Play simulation';}
  function model(){return {speedMmS:Number($('modelSpeed').value),accelMmS2:Number($('modelAccel').value),pressMs:Number($('modelPress').value),releaseMs:Number($('modelPress').value),settleMs:Number($('modelSettle').value)};}
  function replan(){
    try{
      const next=S.plan(project,{mode:$('planning').value,model:model()});
      pause();result=next;project=next.project;now=0;$('seek').max=String(result.totalMs);$('seek').value='0';
      $('rollTitle').textContent=project.title;$('totalTime').textContent=clock(result.totalMs);
      const invalid=result.invalid,late=result.late;
      $('planBadge').className='tag'+(invalid?' error':late?' warning':'');
      $('planBadge').textContent='SIMULATION · '+(invalid?invalid+' unassigned':late?late+' model timing conflicts':'mechanism uncalibrated');
      $('planMessage').className='plan-message'+(invalid?' error':'');
      $('planMessage').textContent=(invalid?invalid+' note(s) have no allocation; see decisions below. ': 'Every pitch has a string allocation. ')+
        (late?late+' preparation window(s) miss the score in this illustrative model. ':'')+
        (result.addedGapMs>0.01?seconds(result.addedGapMs)+' of explicit preparation gaps added. ':'')+
        'Hardware feasibility is unknown. No measurements are implied.';
      renderRange();renderTable();renderFrets();render();$('fileStatus').className='caption';return true;
    }catch(error){$('fileStatus').textContent=error.message;$('fileStatus').className='caption inline-error';return false;}
  }
  function renderRange(){
    const r=result.range,items=[['String 1',r.ranges[0].length?S.name(r.ranges[0][0])+'–'+S.name(r.ranges[0].at(-1)):'Unknown'],['String 2',r.ranges[1].length?S.name(r.ranges[1][0])+'–'+S.name(r.ranges[1].at(-1)):'Unknown'],['Distinct pitches',r.union.length],['Shared pitches',r.overlap.length],['Chromatic holes',r.holes.length?r.holes.map(S.name).join(', '):'None between configured ranges']];
    $('rangeSummary').replaceChildren(...items.map(([label,value])=>{const x=el('span',label);x.append(el('strong',String(value)));return x;}));
    const second=project.strings[1];$('tuningNotice').textContent=second.openMidi===null?'String 2 is unknown. No notes will be assigned to it.':S.name(second.openMidi)+' is '+(second.tuningStatus==='user-configured'?'a user-configured target':'an illustrative tuning scenario')+', not measured tuning.';
    const first=project.tempo[0];$('tempoNote').textContent='Tempo map: '+project.tempo.length+' entry/entries; initial beat unit 1/'+first.beatUnitDenominator+'. Control shows equivalent quarter-note BPM. Meter: '+project.meter.map(m=>m.numerator+'/'+m.denominator+' at tick '+m.atTick).join('; ')+'. Meter alone does not change elapsed time.';
  }
  function renderTable(){
    noteElements=[];
    const rows=result.notes.map(p=>{
      const row=el('tr',null,p.stringId?'':'invalid');
      const values=[p.id,S.name(p.pitchMidi),p.stringId?(p.stringId==='s1'?'1':'2')+' / '+p.fret:'Unassigned',seconds(p.scoreOnsetMs)+' / '+seconds(p.plannedOnsetMs),seconds(p.durationMs)+' / '+Math.round(p.gateRatio*100)+'%',p.prepSlackMs==null?'—':format(p.prepSlackMs)+' ms',p.reason];
      for(let i=0;i<values.length;i++){const td=el('td');if(i===2&&p.stringId)td.append(el('span',values[i],'pill '+p.stringId));else td.textContent=values[i];row.append(td);}
      noteElements.push({row,note:p});return row;
    });
    $('noteRows').replaceChildren(...rows);
    $('restSummary').textContent=project.rests.length?project.rests.map(r=>'Written rest: '+r.voiceId+', '+seconds(S.tickToMs(project,r.onsetTick))+' for '+seconds(S.tickToMs(project,r.onsetTick+r.durationTicks)-S.tickToMs(project,r.onsetTick))).join(' · '):'No explicit rests in this score. Gate gaps are articulation intentions; release is not an acoustic damper.';
  }
  function renderFrets(){
    fretElements={};$('fretLanes').replaceChildren(...project.strings.map(s=>{
      const row=el('div',null,'fret-row'),label=el('div',null,'fret-label');label.append(el('strong','String '+(s.id==='s1'?'1':'2')+' · '+S.name(s.openMidi)));const state=el('span','Released');label.append(state);row.append(label);
      const cells=el('div',null,'fret-cells'),marks=[];for(let f=0;f<=12;f++){const cell=el('span',String(f));cell.title=f===0?'Open string':'Fret '+f;cells.append(cell);marks.push(cell);}row.append(cells);fretElements[s.id]={state,marks};return row;
    }));
  }
  function canvas(id){
    const c=$(id),rect=c.getBoundingClientRect(),width=Math.max(320,rect.width),height=rect.height||(id==='roll'?410:210),dpr=Math.min(root.devicePixelRatio||1,2);
    if(c.width!==Math.round(width*dpr))c.width=Math.round(width*dpr);if(c.height!==Math.round(height*dpr))c.height=Math.round(height*dpr);
    const ctx=c.getContext('2d');if(!ctx)return null;ctx.setTransform(dpr,0,0,dpr,0,0);ctx.clearRect(0,0,width,height);return {ctx,width,height};
  }
  function drawRoll(){
    const c=canvas('roll');if(!c)return;const staticView=$('viewMode').value==='static',base=staticView?0:now;
    const {ctx:g,width:w,height:h}=c,span=staticView?result.totalMs+500:Number($('zoom').value),bottom=h-60,top=26,usable=bottom-top,scale=usable/span;
    const pitches=[...result.range.union,...result.notes.map(n=>n.pitchMidi)];const low=Math.min(...pitches,64),high=Math.max(...pitches,76),count=high-low+1,left=48,cw=(w-left-8)/count;
    g.font='12px Segoe UI, sans-serif';g.textAlign='center';
    for(let pitch=low;pitch<=high;pitch++){
      const x=left+(pitch-low)*cw;g.fillStyle=[1,3,6,8,10].includes(pitch%12)?'#101c2a':'#152233';g.fillRect(x,top,cw-1,h-top);
      if(cw>=23 || pitch%12===0){g.fillStyle='#a9bcd3';g.fillText(S.name(pitch),x+cw/2,h-24);}
    }
    const start=Math.floor(base/1000),end=Math.ceil((base+span)/1000),step=Math.max(1,Math.ceil((end-start)/12));
    for(let sec=start;sec<=end;sec+=step){const y=bottom-(sec*1000-base)*scale;if(y<top)continue;g.strokeStyle='#2a3b51';g.lineWidth=1;g.beginPath();g.moveTo(left,y);g.lineTo(w-8,y);g.stroke();g.fillStyle='#8ba0ba';g.textAlign='right';g.fillText(sec+' s',left-8,y+4);}
    for(const p of result.notes){
      const x=left+(p.pitchMidi-low)*cw+3,scoreBottom=bottom-(p.scoreOnsetMs-base)*scale,scoreTop=scoreBottom-p.durationMs*scale;
      if(scoreBottom>=top&&scoreTop<=bottom){g.strokeStyle=p.stringId?'#6e839b':'#ff9da6';g.setLineDash([3,3]);g.strokeRect(x,Math.max(top,scoreTop),Math.max(2,cw-6),Math.max(1,Math.min(bottom,scoreBottom)-Math.max(top,scoreTop)));g.setLineDash([]);}
      const end=bottom-(p.plannedOnsetMs-base)*scale,start=end-p.durationMs*p.gateRatio*scale;
      if(end<top||start>bottom)continue;
      const nx=x+(p.stringId==='s2'?cw*.43:0),nw=Math.max(3,cw*(p.stringId ? .43 : .82)-4);
      g.fillStyle=colors[p.stringId]||colors.invalid;g.globalAlpha=.78;g.fillRect(nx,Math.max(start,top),nw,Math.max(3,Math.min(end,bottom)-Math.max(start,top)));g.globalAlpha=1;
      if(cw>=34&&Math.min(end,bottom)-Math.max(start,top)>25){g.fillStyle='#0a1b1a';g.textAlign='left';g.font='bold 11px Segoe UI';g.fillText(p.stringId?p.fret===0?'○':String(p.fret):'!',nx+3,Math.min(end,bottom)-7);g.font='12px Segoe UI';}
    }
    for(const r of project.rests){const onset=S.tickToMs(project,r.onsetTick),y=bottom-(onset-base)*scale;if(y<top||y>bottom)continue;g.fillStyle='#a4b5ca';g.font='12px Segoe UI';g.textAlign='left';g.fillText('Rest · '+r.voiceId,left+6,y-5);}
    const nowLine=staticView?bottom-now*scale:bottom;
    g.strokeStyle='#edf4fc';g.lineWidth=2;g.beginPath();g.moveTo(left,nowLine);g.lineTo(w-8,nowLine);g.stroke();g.fillStyle='#edf4fc';g.textAlign='left';g.fillText('NOW',6,nowLine+4);g.fillStyle='#8fa4be';g.font='12px Segoe UI';g.fillText(staticView?'STATIC SCORE OVERVIEW':'PLANNED GATES / OUTLINED SCORE',left,17);
  }
  function drawMechanics(){
    const c=canvas('mechanics');if(!c)return;const staticView=$('viewMode').value==='static';const {ctx:g,width:w,height:h}=c,left=100,right=w-12,span=staticView?result.totalMs:Number($('zoom').value),min=staticView?-1000:now-1000,x=t=>left+(t-min)/(span+1000)*(right-left);
    g.font='12px Segoe UI';g.textAlign='left';
    for(let i=0;i<2;i++){const y=32+i*85;g.fillStyle='#152233';g.fillRect(left,y,right-left,70);g.fillStyle=i===0?colors.s1:colors.s2;g.fillText('String '+(i+1),10,y+20);g.fillStyle='#a4b5ca';g.fillText(S.name(project.strings[i].openMidi)+' · 0–12',10,y+38);}
    const end=staticView?result.totalMs:now+span,step=Math.max(1,Math.ceil((end-min)/1000/12));
    for(let sec=Math.ceil(min/1000);sec*1000<=end;sec+=step){const px=x(sec*1000);g.strokeStyle='#2b3b50';g.lineWidth=1;g.beginPath();g.moveTo(px,24);g.lineTo(px,h-12);g.stroke();g.fillStyle='#8fa4be';g.fillText(sec+'s',px+3,17);}
    for(const p of result.notes)if(p.stringId){
      const row=p.stringId==='s1'?32:117;
      for(const phase of [...p.phases].sort((a,b)=>a.kind==='pick'?1:b.kind==='pick'?-1:0)){
        const a=Math.max(left,x(phase.startMs)),b=Math.min(right,x(phase.endMs));if(b<=a)continue;
        const level=['travel','release'].includes(phase.kind)?0:['press','settle'].includes(phase.kind)?1:2;
        const y=row+3+level*22;g.globalAlpha=phase.kind==='settle'?.45:.85;g.fillStyle=phase.kind==='hold'?colors[p.stringId]:colors[phase.kind];g.fillRect(a,y,Math.max(2,b-a),18);g.globalAlpha=1;
        if(b-a>45){g.fillStyle='#0a1724';g.fillText(phase.kind==='hold'?'f'+p.fret+' hold':phase.kind,a+3,y+13);}
      }
    }
    const current=x(now);g.strokeStyle='#edf4fc';g.lineWidth=2;g.beginPath();g.moveTo(current,23);g.lineTo(current,h-10);g.stroke();
  }
  function render(){
    if(!result)return;$('currentTime').textContent=clock(now);$('seek').value=String(now);$('motionCaption').textContent=$('viewMode').value==='static'?'Fixed notes · moving playhead · seek at any time':'Notes fall toward the now line';drawRoll();drawMechanics();
    for(const {row,note:n}of noteElements)row.className=(n.stringId?'':'invalid')+(now>=n.plannedOnsetMs&&now<n.holdEndMs?' current':'');
    for(const s of project.strings){
      const entry=fretElements[s.id];if(!entry)continue;const active=result.notes.find(p=>p.stringId===s.id&&p.plannedOnsetMs<=now&&p.holdEndMs>now);
      const phase=result.notes.flatMap(p=>p.stringId===s.id?p.phases.map(x=>({...x,fret:p.fret})):[]).find(p=>p.startMs<=now&&p.endMs>now&&p.kind!=='hold'&&p.kind!=='pick');
      entry.state.textContent=active?(active.fret===0?'Open string · intended ring':'Fret '+active.fret+' · intended hold'):phase?'Model '+phase.kind+' · f'+phase.fret:'Released / idle';
      entry.marks.forEach((mark,f)=>mark.className=active?.fret===f?'active '+s.id:'');
    }
  }
  function frame(timestamp){if(!playing)return;if(lastFrame!==null)now=Math.min(result.totalMs,now+Math.max(0,timestamp-lastFrame));lastFrame=timestamp;render();if(now>=result.totalMs){pause();return;}raf=root.requestAnimationFrame(frame);}
  function setTuning(){
    $('customField').hidden=$('tuning').value!=='custom';
    if($('tuning').value==='custom')return;
    const value=$('tuning').value==='unknown'?null:Number($('tuning').value);
    project.strings[1]={...project.strings[1],openMidi:value,tuningStatus:value===59?'user-configured':value===null?'unknown':'scenario'};replan();
  }
  $('play').addEventListener('click',()=>{if(playing){pause();return;}if(now>=result.totalMs)now=0;playing=true;lastFrame=null;$('play').textContent='Pause simulation';raf=root.requestAnimationFrame(frame);});
  $('reset').addEventListener('click',()=>{pause();now=0;render();});
  $('seek').addEventListener('input',()=>{pause();now=Math.max(0,Math.min(result.totalMs,Number($('seek').value)));render();});
  $('tuning').addEventListener('change',setTuning);
  $('applyCustom').addEventListener('click',()=>{try{const value=S.parsePitch($('customPitch').value);project.strings[1]={...project.strings[1],openMidi:value,tuningStatus:'scenario'};replan();}catch(error){$('fileStatus').textContent=error.message;$('fileStatus').className='caption inline-error';}});
  $('demo').addEventListener('change',()=>{const strings=project.strings;project=S.demo($('demo').value);project.strings=strings;$('bpm').value='48';replan();});
  $('bpm').addEventListener('change',()=>{
    const previous=project.tempo,quarter=previous[0].bpm*4/previous[0].beatUnitDenominator,ratio=Number($('bpm').value)/quarter;
    const next={...project,tempo:previous.map(t=>({...t,bpm:t.bpm*ratio}))};
    try{project=S.validate(next);replan();}catch(error){$('bpm').value=String(quarter);$('fileStatus').textContent=error.message;$('fileStatus').className='caption inline-error';}
  });
  $('planning').addEventListener('change',replan);$('zoom').addEventListener('change',render);$('viewMode').addEventListener('change',render);
  if(root.matchMedia?.('(prefers-reduced-motion: reduce)').matches)$('viewMode').value='static';
  for(const id of ['modelSpeed','modelAccel','modelPress','modelSettle'])$(id).addEventListener('change',replan);
  async function file(input,consume,status){
    const selected=input.files?.[0];if(!selected)return;
    try{if(selected.size>5*1024*1024)throw new Error('File exceeds the 5 MB local import limit.');const raw=JSON.parse(await selected.text());consume(raw);$(status).className='caption';}
    catch(error){$(status).textContent=error.message;$(status).className='caption inline-error';}finally{input.value='';}
  }
  $('scoreFile').addEventListener('change',()=>file($('scoreFile'),raw=>{
    const next=S.validate(raw);if(next.strings[0].openMidi!==64)throw new Error('This view keeps string 1 at the E4 reference. Use an E4 score; no transposition is performed.');
    project=next;const value=next.strings[1].openMidi;$('tuning').value=value===null?'unknown':['59','57','55','52','50','64'].includes(String(value))?String(value):'custom';$('customField').hidden=$('tuning').value!=='custom';$('customPitch').value=value===null?'':S.name(value).replace('♯','#');$('bpm').value=String(next.tempo[0].bpm*4/next.tempo[0].beatUnitDenominator);
    replan();$('fileStatus').textContent='Loaded validated local score. Calibration fields are deliberately not treated as measurements.';
  },'fileStatus'));
  $('export').addEventListener('click',()=>{const blob=new Blob([JSON.stringify(project,null,2)],{type:'application/json'}),url=URL.createObjectURL(blob),a=el('a');a.href=url;a.download='two-string-score.json';a.click();root.setTimeout(()=>URL.revokeObjectURL(url),1000);});
  $('logFile').addEventListener('change',()=>file($('logFile'),raw=>{
    evidence=S.readLegacy(raw);$('evidenceContent').hidden=false;$('evidenceStatus').className='caption';$('evidenceStatus').textContent=evidence.label+'. '+evidence.notes.length+' note records.'+(evidence.flags.length?' Truncated data: '+evidence.flags.join(', '):'');
    $('clockStatus').textContent=evidence.sync?'The imported report includes board/host sync (±'+format(evidence.sync.uncertaintyMs,1)+' ms). It provides no alignment to this simulation; cross-score timing comparisons are withheld.':'Clock alignment unknown. Board and host times stay separate; acoustic delays and score overlays are withheld.';
    $('evidenceRows').replaceChildren(...evidence.notes.slice(0,500).map(n=>{const row=el('tr');for(const value of [n.index+1+' / f'+n.fret,format(n.scheduledMs,1),format(n.actualMs,1),format(n.firmwareLateMs,1),format(n.onsetHostMs,1)])row.append(el('td',value));return row;}));
  },'evidenceStatus'));
  root.addEventListener('resize',render);document.addEventListener('visibilitychange',()=>{if(document.hidden){pause();render();}});root.addEventListener('pagehide',pause);
  root.TwoStringApp={getState:()=>({project,result,now,playing,evidence}),replan,pause,render};
  replan();
})(globalThis);
