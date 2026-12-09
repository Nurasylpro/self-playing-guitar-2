/* Real, opt-in local signal inspection. No speaker path, recording, or network. */
(function(root,factory){const api=factory();if(typeof module==='object'&&module.exports)module.exports=api;else root.TwoStringMicrophone=api;})(typeof globalThis!=='undefined'?globalThis:this,function(){
  'use strict';
  class Inspector {
    constructor(options={}){
      this.env=options.env || globalThis;this.onUpdate=options.onUpdate || (()=>{});
      this.generation=0;this.stream=null;this.context=null;this.source=null;this.analyser=null;this.timer=null;
      this.state={status:'off',message:'Microphone is off.',frames:0,samples:0,rms:0,peak:0,clipCount:0,waveform:[],spectrum:[],lastSampleMs:null,device:'Not selected',settings:{}};
    }
    publish(patch){this.state={...this.state,...patch};this.onUpdate(this.state);}
    async enable(){
      const generation=++this.generation;await this.cleanup();
      if(generation!==this.generation)return false;
      this.publish({status:'requesting',message:'Waiting for microphone permission. Cancel stays available.',frames:0,samples:0,rms:0,peak:0,clipCount:0,lastSampleMs:null,waveform:[],spectrum:[],device:'Waiting for permission',settings:{}});
      try{
        const media=this.env.navigator?.mediaDevices;
        const Audio=this.env.AudioContext || this.env.webkitAudioContext;
        if(!media?.getUserMedia || !Audio)throw new Error('Microphone capture is unavailable here. Try this local page in a supported secure context or localhost.');
        const stream=await media.getUserMedia({audio:{echoCancellation:false,noiseSuppression:false,autoGainControl:false,channelCount:1},video:false});
        if(generation!==this.generation){stream.getTracks().forEach(t=>t.stop());return false;}
        this.stream=stream;
        const track=stream.getAudioTracks()[0];if(!track)throw new Error('No audio track was provided.');
        this.context=new Audio();const context=this.context;
        let timeout;
        try{await Promise.race([context.resume(),new Promise((_,reject)=>{timeout=this.env.setTimeout(()=>reject(new Error('Audio context did not start. Click Enable microphone again.')),4000);})]);}
        finally{this.env.clearTimeout(timeout);}
        if(generation!==this.generation)return false;
        if(context.state!=='running'||track.readyState!=='live')throw new Error('Audio context or microphone track is not running.');
        this.source=context.createMediaStreamSource(stream);this.analyser=context.createAnalyser();this.analyser.fftSize=2048;
        this.source.connect(this.analyser); // Deliberately no connection to destination/speakers.
        const samples=new Float32Array(this.analyser.fftSize),spectrum=new Uint8Array(this.analyser.frequencyBinCount);
        this.publish({status:'waiting',message:'Stream opened; waiting for actual sample windows.',device:track.label || 'System default audio input',settings:{...track.getSettings?.(),sampleRate:context.sampleRate},trackState:track.readyState,trackMuted:track.muted,contextState:context.state});
        const sample=()=>{
          if(generation!==this.generation)return;
          if(track.readyState!=='live'){this.fail('Microphone disconnected or permission removed.',generation);return;}
          if(context.state!=='running'||track.muted||!track.enabled){this.publish({status:'muted',message:track.muted||!track.enabled?'Track is muted or disabled; no signal claim.':'Audio context is suspended; no signal claim.',trackMuted:track.muted,contextState:context.state,rms:0,peak:0,waveform:[],spectrum:[]});return;}
          try{
            this.analyser.getFloatTimeDomainData(samples);this.analyser.getByteFrequencyData(spectrum);
            let energy=0,peak=0,clipped=0;
            for(const x of samples){if(!Number.isFinite(x))throw new Error('Nonfinite microphone samples.');energy+=x*x;peak=Math.max(peak,Math.abs(x));if(Math.abs(x)>=.98)clipped++;}
            const rms=Math.sqrt(energy/samples.length);
            this.publish({status:'live',message:rms<.0001?'Capture active. This window is silent or very quiet; guitar signal is not established.':'Capture active. Level comes from actual input; it does not verify a note or string.',
              frames:this.state.frames+1,samples:this.state.samples+samples.length,rms,peak,clipCount:this.state.clipCount+clipped,windowClips:clipped,
              waveform:Array.from(samples),spectrum:Array.from(spectrum),lastSampleMs:this.env.performance.now(),trackState:track.readyState,trackMuted:track.muted,contextState:context.state});
          }catch(error){this.fail(error.message,generation);}
        };
        track.onended=()=>this.fail('Microphone disconnected or permission removed.',generation);
        track.onmute=()=>{if(generation===this.generation)this.publish({status:'muted',message:'Track is muted; no signal claim.',trackMuted:true,rms:0,peak:0,waveform:[],spectrum:[]});};
        this.timer=this.env.setInterval(sample,50);
        return true;
      }catch(error){if(generation===this.generation){await this.cleanup();if(generation===this.generation)this.publish({status:'error',message:error.name==='NotAllowedError'?'Microphone permission denied. No audio captured.':error.message,device:'Unavailable',waveform:[],spectrum:[],rms:0,peak:0,contextState:'closed',trackState:'ended',lastSampleMs:null});}return false;}
    }
    async fail(message,generation){if(generation!==this.generation)return;const failureGeneration=++this.generation;await this.cleanup();if(failureGeneration!==this.generation)return;this.publish({status:'error',message,rms:0,peak:0,waveform:[],spectrum:[],contextState:'closed',trackState:'ended',lastSampleMs:null});}
    async cleanup(){
      if(this.timer!=null)this.env.clearInterval(this.timer);this.timer=null;
      this.source?.disconnect();this.source=null;this.analyser=null;
      const stream=this.stream;this.stream=null;
      if(stream)for(const track of stream.getTracks()){track.onended=null;track.onmute=null;track.stop();}
      const context=this.context;this.context=null;
      if(context&&context.state!=='closed')try{await context.close();}catch(_){}
    }
    async disable(){const generation=++this.generation;await this.cleanup();if(generation!==this.generation)return;this.publish({status:'off',message:'Microphone is off. Tracks and analysis stopped.',rms:0,peak:0,waveform:[],spectrum:[],lastSampleMs:null,device:'Not selected',settings:{}});}
  }
  return {Inspector};
});
