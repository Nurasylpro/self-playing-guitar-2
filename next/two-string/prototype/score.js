/* Offline score and illustrative planner. No device access or hardware transport. */
(function (root, factory) {
  const api = factory();
  if (typeof module === 'object' && module.exports) module.exports = api;
  else root.TwoStringScore = api;
})(typeof globalThis !== 'undefined' ? globalThis : this, function () {
  'use strict';
  const PPQ = 480, LIMIT = 2000;
  const NAMES = ['C', 'C♯', 'D', 'D♯', 'E', 'F', 'F♯', 'G', 'G♯', 'A', 'A♯', 'B'];
  const MODEL = Object.freeze({ scaleMm: 647.7, speedMmS: 300, accelMmS2: 2000,
    pressMs: 80, releaseMs: 80, settleMs: 50, pickLeadMs: 40, pickRecoveryMs: 180 });
  const num = (v, label, min, max) => {
    if (typeof v !== 'number' || !Number.isFinite(v) || v < min || v > max) throw new Error(label + ' must be a finite number from ' + min + ' to ' + max + '.');
    return v;
  };
  const integer = (v, label, min, max) => {
    num(v, label, min, max); if (!Number.isInteger(v)) throw new Error(label + ' must be an integer.'); return v;
  };
  const text = (v, label, max = 120) => {
    if (typeof v !== 'string' || !v.trim() || v.length > max) throw new Error(label + ' must be nonempty text, at most ' + max + ' characters.');
    return v;
  };
  const arr = (v, label, max = LIMIT) => { if (!Array.isArray(v) || v.length > max) throw new Error(label + ' must be an array with at most ' + max + ' entries.'); return v; };
  const record = (v, label) => { if (!v || typeof v !== 'object' || Array.isArray(v)) throw new Error(label + ' must be an object.'); return v; };
  function name(midi) { return midi === null ? 'Unknown' : NAMES[((midi % 12) + 12) % 12] + (Math.floor(midi / 12) - 1); }
  function parsePitch(value) {
    if (typeof value !== 'string') throw new Error('Enter a note such as B3, G3, or F#3.');
    const m = /^([A-Ga-g])([#♯b♭]?)(-?\d)$/.exec(value.trim());
    if (!m) throw new Error('Enter a note such as B3, G3, or F#3.');
    const offsets = {C:0,D:2,E:4,F:5,G:7,A:9,B:11};
    const midi = (Number(m[3]) + 1) * 12 + offsets[m[1].toUpperCase()] + (/[#♯]/.test(m[2]) ? 1 : /[b♭]/.test(m[2]) ? -1 : 0);
    return integer(midi, 'Pitch', 0, 115); // twelve frets must remain in MIDI range
  }
  function validate(raw) {
    record(raw, 'Score');
    if (raw.version !== 1 || raw.mode !== 'simulation') throw new Error('Use a version 1 score with mode "simulation".');
    const ppq = integer(raw.ppq, 'PPQ', 1, 96000);
    const tempo = arr(raw.tempo, 'Tempo map', 128).map((x, i) => {
      record(x, 'Tempo entry');
      const denominator = integer(x.beatUnitDenominator, 'Tempo beat unit', 1, 32);
      if (![1,2,4,8,16,32].includes(denominator)) throw new Error('Tempo beat unit must be a power-of-two note denominator.');
      return {atTick: integer(x.atTick, 'Tempo tick', 0, 1e8), bpm: num(x.bpm, 'BPM', 10, 400), beatUnitDenominator: denominator};
    });
    checkMap(tempo, 'Tempo');
    const meter = arr(raw.meter, 'Meter map', 128).map(x => {
      record(x, 'Meter entry'); const denominator = integer(x.denominator, 'Meter denominator', 1, 32);
      if (![1,2,4,8,16,32].includes(denominator)) throw new Error('Meter denominator must be a power of two.');
      return {atTick:integer(x.atTick,'Meter tick',0,1e8), numerator:integer(x.numerator,'Meter numerator',1,32), denominator};
    });
    checkMap(meter, 'Meter');
    const strings = arr(raw.strings, 'Strings', 2).map((x, i) => {
      record(x, 'String'); if (x.id !== 's' + (i + 1) || x.minFret !== 0 || x.maxFret !== 12) throw new Error('Exactly s1 and s2 with frets 0–12 are required.');
      return {id:x.id, openMidi:x.openMidi === null ? null : integer(x.openMidi, 'Open string pitch', 0, 115), minFret:0, maxFret:12,
        tuningStatus:['existing-reference','user-configured','unknown','scenario','measured'].includes(x.tuningStatus) ? x.tuningStatus : 'user-configured', calibration:null};
    });
    if (strings.length !== 2) throw new Error('Exactly two strings are required.');
    const ids = new Set();
    const notes = arr(raw.notes, 'Notes').map(x => {
      record(x, 'Note'); const id = text(x.id, 'Note ID'); if (ids.has(id)) throw new Error('Duplicate note ID: ' + id); ids.add(id);
      if (x.articulation !== 'pluck') throw new Error('Only explicit pluck articulation is supported. Slides and bends need a validated mechanism.');
      if (x.preferredString != null && !['s1','s2'].includes(x.preferredString)) throw new Error('Invalid preferred string.');
      return {id, voiceId:text(x.voiceId,'Voice ID'),pitchMidi:integer(x.pitchMidi,'Note pitch',0,127),onsetTick:integer(x.onsetTick,'Note onset',0,1e8),
        durationTicks:integer(x.durationTicks,'Note duration',1,1e8),gateRatio:num(x.gateRatio,'Gate ratio',0,1),preferredString:x.preferredString || null,articulation:'pluck'};
    });
    const rests = arr(raw.rests || [],'Rests').map(x => {
      record(x,'Rest'); const id=text(x.id,'Rest ID'); if(ids.has(id))throw new Error('Duplicate event ID: '+id);ids.add(id);
      return {id,voiceId:text(x.voiceId,'Rest voice'),onsetTick:integer(x.onsetTick,'Rest onset',0,1e8),durationTicks:integer(x.durationTicks,'Rest duration',1,1e8)};
    });
    for(const r of rests) for(const n of notes) if(n.voiceId===r.voiceId && n.onsetTick < r.onsetTick+r.durationTicks && n.onsetTick+n.durationTicks > r.onsetTick) throw new Error('A rest overlaps a note in voice '+r.voiceId+'.');
    return {version:1,mode:'simulation',title:text(raw.title || 'Imported score','Title'),ppq,tempo,meter,strings,notes,rests};
  }
  function checkMap(map, label) {
    if(!map.length || map[0].atTick !== 0) throw new Error(label+' map must start at tick 0.');
    for(let i=1;i<map.length;i++)if(map[i].atTick<=map[i-1].atTick)throw new Error(label+' map must have strictly increasing ticks.');
  }
  function tickToMs(project, tick) {
    let ms=0;
    for(let i=0;i<project.tempo.length;i++){
      const t=project.tempo[i], end=Math.min(tick,project.tempo[i+1]?.atTick ?? tick);
      if(end>t.atTick)ms+=(end-t.atTick)*60000/(t.bpm*project.ppq*4/t.beatUnitDenominator);
      if(tick<=end)break;
    }
    return ms;
  }
  function candidates(project, pitch) {
    return project.strings.flatMap(s => s.openMidi === null ? [] : pitch>=s.openMidi && pitch<=s.openMidi+12 ? [{stringId:s.id,fret:pitch-s.openMidi}] : []);
  }
  function rangeInfo(project) {
    const ranges=project.strings.map(s=>s.openMidi===null?[]:Array.from({length:13},(_,i)=>s.openMidi+i));
    const union=[...new Set(ranges.flat())].sort((a,b)=>a-b), overlap=ranges[0].filter(x=>ranges[1].includes(x));
    const holes=[];if(union.length)for(let n=union[0];n<=union.at(-1);n++)if(!union.includes(n))holes.push(n);
    return {ranges,union,overlap,holes};
  }
  const position = (fret, model=MODEL) => model.scaleMm * (1-2**(-fret/12));
  function travelMs(distance, model=MODEL) {
    const d=Math.abs(distance),v=model.speedMmS,a=model.accelMmS2;
    if(!d)return 0;
    return (d<v*v/a ? 2*Math.sqrt(d/a) : d/v+v/a)*1000;
  }
  function validateModel(raw) {
    const m={...MODEL,...raw};
    for(const [k,v]of Object.entries(m))num(v,'Model '+k,k==='pickLeadMs'?0:0.001,k==='scaleMm'?2000:1e6);
    return m;
  }
  function mechanics(note, assignment, previous, performanceOnset, durationMs, model) {
    const fret=assignment.fret, from=previous?.carriageFret ?? previous?.fret ?? 0;
    const connected=Boolean(previous && fret>0 && previous.fret===fret && previous.gateRatio===1 && Math.abs(previous.holdEndMs-performanceOnset)<.0001);
    const release=0; // The preceding note owns its gate-end release reservation.
    const travel=travelMs(position(fret || from,model)-position(from,model),model);
    const press=fret>0&&!connected ? model.pressMs : 0, settle=fret>0&&!connected ? model.settleMs : 0;
    const command=performanceOnset-model.pickLeadMs;
    const pickReady=previous?previous.pickCommandMs+model.pickRecoveryMs:-Infinity;
    // Open-string lookahead: released carriage travel may run during an open hold;
    // press/contact still waits for that hold to end. All of this is illustrative.
    const earliest=connected?pickReady:previous ? (previous.fret===0 ? Math.max(previous.plannedOnsetMs,pickReady) : Math.max(previous.holdEndMs+model.releaseMs,pickReady)) : -Infinity;
    const contactNotBefore=connected?-Infinity:previous?.holdEndMs ?? -Infinity;
    const earliestEnd = Math.max(earliest+release+travel,contactNotBefore)+press+settle;
    const minimumOnset=Math.max(earliestEnd,pickReady)+model.pickLeadMs;
    let start=Math.max(earliest,command-release-travel-press-settle);
    const phases=[]; let t=start;
    const add=(kind,ms)=>{if(ms>0){phases.push({kind,startMs:t,endMs:t+ms,modeled:true});t+=ms;}};
    add('release',release);add('travel',travel);
    t=Math.max(t,contactNotBefore);add('press',press);add('settle',settle);
    const prepEnd=t, slack=previous ? command-Math.max(earliestEnd,pickReady) : null;
    phases.push({kind:'pick',startMs:command,endMs:command+model.pickRecoveryMs,modeled:true});
    const holdEnd=performanceOnset+durationMs*note.gateRatio;
    phases.push({kind:'hold',startMs:performanceOnset,endMs:holdEnd,modeled:true});
    if(fret>0)phases.push({kind:'release',startMs:holdEnd,endMs:holdEnd+model.releaseMs,modeled:true});
    return {phases,pickCommandMs:command,holdEndMs:holdEnd,prepSlackMs:slack,minimumOnset,carriageFret:fret||from,connected,
      travelMm:Math.abs(position(fret||from,model)-position(from,model)),modelLateMs:slack===null?0:Math.max(0,-slack)};
  }
  function plan(raw, options={}) {
    const project=validate(raw), model=validateModel(options.model), adaptive=options.mode==='adaptive';
    const notes=project.notes.map(n=>({...n,scoreOnsetMs:tickToMs(project,n.onsetTick),durationMs:tickToMs(project,n.onsetTick+n.durationTicks)-tickToMs(project,n.onsetTick)})).sort((a,b)=>a.onsetTick-b.onsetTick||a.id.localeCompare(b.id));
    const groups=[];for(const n of notes){if(groups.at(-1)?.[0].onsetTick===n.onsetTick)groups.at(-1).push(n);else groups.push([n]);}
    let beam=[{cost:0,resources:{s1:null,s2:null},plans:[],shift:0,added:0}];
    for(const group of groups){
      const next=[];
      for(const state of beam){
        const combos=[];
        function enumerate(i, chosen){
          if(i===group.length){combos.push(chosen);return;}
          if(group.length>2)return;
          for(const c of candidates(project,group[i].pitchMidi)){
            if(chosen.some(x=>x.stringId===c.stringId))continue;
            const prev=state.resources[c.stringId];
            if(prev && prev.scoreHoldEndMs>group[i].scoreOnsetMs+0.0001)continue;
            enumerate(i+1,[...chosen,c]);
          }
        }
        enumerate(0,[]);
        if(!combos.length){
          const onsetStrings=new Set(group.flatMap(n=>candidates(project,n.pitchMidi).map(c=>c.stringId)));
          const activeCount=notes.filter(n=>n.scoreOnsetMs<group[0].scoreOnsetMs&&n.scoreOnsetMs+n.durationMs*n.gateRatio>group[0].scoreOnsetMs+.0001).length+group.length;
          const rejected=group.map(n=>({...n,stringId:null,fret:null,plannedOnsetMs:n.scoreOnsetMs+state.shift,pickCommandMs:null,holdEndMs:n.scoreOnsetMs+n.durationMs*n.gateRatio,
            phases:[],prepSlackMs:null,feasibility:'infeasible',modelLateMs:0,reason:!candidates(project,n.pitchMidi).length?(project.strings.some(s=>s.openMidi===null)?'No configured string can play this pitch; string 2 may be unknown.':'Pitch outside both strings; no transposition applied.'):
              activeCount>2?'Required simultaneous attacks or holds exceed two string resources.':onsetStrings.size<group.length?'Onset conflict: both pitches require the same sole string.':'No allocation found in the bounded 32-path search; overlapping holds compete for a string.'}));
          next.push({...state,cost:state.cost+1e10*group.length,plans:[...state.plans,...rejected]});continue;
        }
        for(const combo of combos){
          let onset=group[0].scoreOnsetMs+state.shift;
          let transitions=group.map((n,i)=>mechanics(n,combo[i],state.resources[combo[i].stringId],onset,n.durationMs,model));
          if(adaptive){onset=Math.max(onset,...transitions.map(t=>t.minimumOnset));transitions=group.map((n,i)=>mechanics(n,combo[i],state.resources[combo[i].stringId],onset,n.durationMs,model));}
          const added=onset-(group[0].scoreOnsetMs+state.shift),resources={...state.resources},plans=[];
          let priorPlans=state.plans;
          let cost=state.cost+added*4;
          group.forEach((n,i)=>{
            const c=combo[i],t=transitions[i];
            const p={...n,...c,...t,plannedOnsetMs:onset,scoreHoldEndMs:n.scoreOnsetMs+n.durationMs*n.gateRatio,addedGapMs:added,
              feasibility:'unknown',reason:t.modelLateMs>0.001?'Illustrative preparation misses this onset; hardware feasibility unknown.':'Pitch assignment valid; hardware limits and damping uncalibrated.'};
            if(t.connected){const id=state.resources[c.stringId].id;priorPlans=priorPlans.map(old=>old.id===id?{...old,phases:old.phases.filter(phase=>phase.kind!=='release')}:old);}
            resources[c.stringId]=p;plans.push(p);cost+=t.travelMm+t.modelLateMs*10+(n.preferredString&&n.preferredString!==c.stringId?20:0);
          });
          next.push({resources,plans:[...priorPlans,...plans],cost,shift:state.shift+added,added:state.added+added});
        }
      }
      beam=next.sort((a,b)=>a.cost-b.cost).slice(0,32);
    }
    const result=beam[0];
    const totalMs=Math.max(1000,...result.plans.map(p=>Math.max(p.plannedOnsetMs+p.durationMs,...p.phases.map(x=>x.endMs))));
    return {project,notes:result.plans,model,mode:adaptive?'adaptive':'strict',totalMs,addedGapMs:result.added,
      invalid:result.plans.filter(p=>p.feasibility==='infeasible').length,late:result.plans.filter(p=>p.modelLateMs>0.001).length,
      range:rangeInfo(project),search:'32-path beam; illustrative preparation cost, not a global optimum'};
  }
  function demo(kind='study') {
    const base={version:1,mode:'simulation',title:'Original two-string study',ppq:PPQ,tempo:[{atTick:0,bpm:48,beatUnitDenominator:4}],meter:[{atTick:0,numerator:4,denominator:4}],
      strings:[{id:'s1',openMidi:64,minFret:0,maxFret:12,tuningStatus:'existing-reference'},{id:'s2',openMidi:59,minFret:0,maxFret:12,tuningStatus:'user-configured'}],notes:[],rests:[]};
    const add=(pitch,onset,duration,voice,gate=.6)=>base.notes.push({id:'n'+(base.notes.length+1),voiceId:voice,pitchMidi:pitch,onsetTick:Math.round(onset*PPQ),durationTicks:Math.round(duration*PPQ),gateRatio:gate,preferredString:voice==='melody'?'s1':'s2',articulation:'pluck'});
    if(kind==='study')[[64,59],[68,64],[71,63],[69,66],[68,64],[66,63],[64,59]].forEach((p,i)=>{const d=i===6?4:2;add(p[0],i*2,d,'melody');add(p[1],i*2,d,'accompaniment');});
    else if(kind==='melody'){
      base.title='Original melody with a written rest';
      [[64,0],[66,2],[68,4],[71,8],[69,10],[64,12]].forEach(([p,b])=>add(p,b,b===12?4:2,'melody',.65));
      base.rests=[{id:'r1',voiceId:'melody',onsetTick:6*PPQ,durationTicks:2*PPQ}];
    }else if(kind==='conflict'){
      base.title='Diagnostic: two low notes compete for one string';add(59,0,2,'melody');add(62,0,2,'accompaniment');add(72,4,2,'melody');add(74,4,2,'accompaniment');
    }else if(kind==='capacity'){
      base.title='Diagnostic: three attacks exceed capacity';add(64,0,2,'melody');add(68,0,2,'accompaniment');add(71,0,2,'third');
    }else throw new Error('Unknown demo.');
    return validate(base);
  }
  function readLegacy(raw) {
    record(raw,'Report');if(raw.version!==2)throw new Error('Only the existing version 2 song-monitor JSON report is supported.');
    const notes=arr(raw.notes,'Report notes',10000).map((n,i)=>{
      record(n,'Report note');const optional=(v,label)=>v==null?null:num(v,label,-1e12,1e12);
      return {index:integer(n.index,'Report note index',0,100000),fret:integer(n.fret,'Report fret',0,12),scheduledMs:optional(n.scheduledMs,'Scheduled board time'),actualMs:optional(n.actualMs,'Actual board time'),
        onsetHostMs:optional(n.onsetHostMs,'Estimated host onset'),firmwareLateMs:optional(n.firmwareLateMs,'Board lateness'),extraGapMs:optional(n.extraGapMs,'Added gap'),encoderPeak:optional(n.encoderPeak,'Encoder peak')};
    });
    let sync=null;
    if(raw.sync){record(raw.sync,'Clock sync');sync={boardMs:num(raw.sync.boardMs,'Sync board time',0,2**32-1),hostMs:num(raw.sync.hostMs,'Sync host time',0,1e12),uncertaintyMs:num(raw.sync.uncertaintyMs,'Sync uncertainty',0,1e6)};}
    // Preserve raw data in memory for review. It is never executed or used as a score.
    return {version:2,notes,sync,raw,flags:Object.keys(raw).filter(k=>/^truncated/.test(k)&&raw[k]),
      label:'Imported single-string report; independent clock, not synchronized to this simulation'};
  }
  return {PPQ,MODEL,name,parsePitch,validate,tickToMs,candidates,rangeInfo,position,travelMs,plan,demo,readLegacy};
});
