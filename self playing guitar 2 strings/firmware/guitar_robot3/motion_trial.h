// RAM-only motion trials. Included inside namespace guitar after cmdSet().
uint32_t motionCalibrationKey(){
  uint32_t h=2166136261u;
  auto add=[&](float value){union{float f;uint32_t u;}bits;bits.f=value;h=(h^bits.u)*16777619u;};
  for(int i:{MM_REV,SLIDE_PPR,PRESS_PPR,SPOOL,FOLLOW,MAX_TRAVEL,PRESS_DEG,HOME_BACKOFF,SLIDE_REV,PRESS_REV,SONG_PROFILE,SONG_RAMP})add(cfg(i));
  for(int n=1;n<=MAX_FRET;n++){add(fretMm[n]);add(fretPress[n]);add(fretTrim[n]);}
  return h;
}
int motionPassedMask(){return motionCandidateKey==motionCalibrationKey()?motionPassed:0;}
void motionTrialEnd(bool success){
  if(!motionTrialActive){if(success)err("no motion test is active");else ok("motion trial ended; saved settings active");return;}
  success=success&&!motionTrialFaulted&&exclusiveIdle()&&neutral&&encOk&&encValid;
  if(!exclusiveIdle())stopAll();
  if(success){
    uint32_t key=motionCalibrationKey();bool same=motionCandidateKey==key;
    for(int i=0;i<MOTION_KEYS;i++)same=same&&motionCandidate[i]==cfg(motionKeys[i]);
    if(!same)motionPassed=0;
    for(int i=0;i<MOTION_KEYS;i++)motionCandidate[i]=cfg(motionKeys[i]);
    motionCandidateKey=key;motionPassed|=motionTrialKind;
  }
  for(int i=0;i<MOTION_KEYS;i++)params[motionKeys[i]].val=motionBefore[i];
  motionTrialActive=false;motionTrialWasBusy=false;
  ok(success?"motion trial passed; saved settings restored":"motion trial ended; saved settings restored");
}
void motionTrialBegin(int kind){
  if(motionTrialActive||!exclusiveIdle()||pick.isRunning()){err("stop other movement or tests first");return;}
  if((kind!=1&&kind!=2)||!homed||!neutral||!encOk||!encValid||!motorOn[0]||!motorOn[1]){err("Home, Set neutral and enable slide/press before testing");return;}
  for(int i=0;i<MOTION_KEYS;i++)motionBefore[i]=cfg(motionKeys[i]);
  motionTrialActive=true;motionTrialFaulted=false;motionTrialKind=kind;motionTrialAt=millis();
  motionTrialPeak=0;motionTrialLastMs=0;motionTrialWasBusy=false;motionTrialHomeError=NAN;
  ok("motion trial started; limits are temporary");
}
void motionTrialSet(const char* key,float value){
  if(!motionTrialActive||!exclusiveIdle()){err("start a motion trial and wait for idle before changing trial limits");return;}
  int found=-1;for(int i=0;i<MOTION_KEYS;i++)if(!strcmp(key,params[motionKeys[i]].key))found=motionKeys[i];
  if(found<0||!validParam(found,value)){err("invalid trial limit");return;}
  params[found].val=value;motionTrialAt=millis();ok(String("trial ")+key+" = "+String(value,3));
}
void motionTrialApply(){
  if(motionTrialActive||!exclusiveIdle()||pick.isRunning()){err("finish testing and stop movement before Apply");return;}
  if(motionPassedMask()!=3){err("both motion tests must pass with the same limits and calibration before Apply");return;}
  for(int i=0;i<MOTION_KEYS;i++){params[motionKeys[i]].val=motionCandidate[i];saveParam(motionKeys[i]);}
  motionPassed=0;ok("tested motion limits applied; songs use 100% of these limits");
}
void motionTrialTick(){
  if(!motionTrialActive)return;
  if(millis()-motionTrialAt>4000){stopAll();motionTrialEnd(false);err("motion trial stopped: browser heartbeat lost; saved limits restored");return;}
  if(!encOk||!encValid){stopAll();motionTrialEnd(false);err("motion trial stopped: encoder reference unavailable");return;}
  motionTrialPeak=std::max(motionTrialPeak,fabsf(encError()));
  bool moving=busy()||homeState!=H_IDLE||neutralState!=Z_IDLE;
  if(moving&&!motionTrialWasBusy)motionTrialStarted=millis();
  if(!moving&&motionTrialWasBusy)motionTrialLastMs=millis()-motionTrialStarted;
  motionTrialWasBusy=moving;
}
