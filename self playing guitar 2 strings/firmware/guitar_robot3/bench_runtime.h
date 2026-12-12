#pragma once
// Included inside namespace guitar after existing motion/command helpers.
// Diagnostic-only moving residuals; no independent-axis catch-up motion.
TwoWire slideWire(1);
benchenc::As5600Bus benchSlideBus(slideWire), benchPressBus(Wire);
benchenc::Tracker benchSlide(benchenc::Config{}), benchPress(benchenc::Config{});
bool benchStorageOk=false, benchArmed=false, benchFault=false;
bool benchManualPick=false;
bool benchSlidePending=false, benchLastRunning=false, benchMoveHasSlide=false;
bool benchHomeSampling=false;
bool benchStopSettling=false;
char benchBootId[24]{};
char benchEncoderFaultDetail[320]{};
uint64_t benchIgnoredReported[2]={0,0};uint32_t benchIgnoredWarnMs=0;
const char* benchFaultReason="none";
uint32_t benchLastHostMs=0,benchSlidePoll=0;
uint64_t benchStoppedUs=0,benchMaximumLoopGapUs=0,benchLastLoopUs=0;
double benchHomeRaw=0,benchHomeCommand=0;
int benchHomePhase=-1,benchSlideDirection=0;
float benchSlideToleranceMm(){return cfg(SLIDE_ENCODER_TOL);}
double benchPeakSlideMm=0,benchPeakPressDeg=0;
double benchFaultSlideMm=benchenc::unknown(),benchFaultPressDeg=benchenc::unknown();
uint64_t benchFaultAtUs=0;
uint64_t benchPressReferenceGeneration=1;
void benchPressReferenceChanged(){++benchPressReferenceGeneration;}
struct BenchTrace {uint64_t us;float slideCommand,slideMeasured,pressCommand,pressMeasured;uint8_t flags;};
BenchTrace benchTrace[512];uint32_t benchTraceCount=0;

benchenc::Config benchConfig(bool slide,int direction=1){
  benchenc::Config c;c.direction=direction;
  // Bound configured commands (including song scaling and Home), not the UI's
  // unrelated maximum selectable value. Allow modest physical overshoot.
  // Use the speed the motors can actually be commanded to right now: the song
  // multiplier (songSpeedPct) only applies while a song is playing, exactly as
  // in the move planner. Home and manual moves use the plain saved limits, so a
  // high songSpeedPct no longer makes a short encoder read delay look like a
  // possible half-turn during Home.
  double scale=songState!=SG_IDLE?std::max(1.0,double(cfg(SONG_SPEED))/100.0):1.0;
  double velocity=slide?std::max(double(cfg(HOME_SPEED)),std::min(double(cfg(SLIDE_SPEED))*scale,double(params[SLIDE_SPEED].hi))):std::min(double(cfg(PRESS_SPEED))*scale,double(params[PRESS_SPEED].hi));
  double acceleration=slide?std::min(double(cfg(SLIDE_ACCEL))*scale*scale,double(params[SLIDE_ACCEL].hi)):std::min(double(cfg(PRESS_ACCEL))*scale*scale,double(params[PRESS_ACCEL].hi));
  double units=slide?360.0/cfg(MM_REV):1.0;
  c.maximumVelocityDegS=velocity*units*1.25;
  c.maximumAccelerationDegS2=acceleration*units*1.5;
  c.maximumGapUs=12000;c.maximumReadUs=5000;return c;
}
bool benchStoragePreflight(){
#ifndef DIAGNOSTIC_NATIVE
  for(const char* name:{"guitar","fretmm","fdepth","trim","frets","bw_meta"}){
    nvs_handle_t handle;esp_err_t code=::nvs_open(name,NVS_READONLY,&handle);
    if(code==ESP_OK)::nvs_close(handle);
    else if(code!=ESP_ERR_NVS_NOT_FOUND){benchFaultReason="NVS read/open error";return false;}
  }
#endif
  return true;
}
void benchInit(){
  snprintf(benchBootId,sizeof(benchBootId),"%08lx%08lx",(unsigned long)benchBootRandom(),(unsigned long)benchBootRandom());
  benchSlide.configure(benchConfig(true));benchPress.configure(benchConfig(false));
  benchSlideBus.begin(16,17,400000,2);benchPressBus.begin(21,22,400000,2);
  benchStoppedUs=benchNowUs();benchLastHostMs=millis();
}
// True when no step has been commanded since this tracker's last accepted sample.
bool benchAtRestSince(const benchenc::Tracker& tracker){
  return !pulses::snapshot().running&&benchStoppedUs<=tracker.state().nominalTimeUs;
}
void benchReadPress(){
  auto limits=benchConfig(false);benchPress.updateMotionLimits(limits.maximumVelocityDegS,limits.maximumAccelerationDegS2);
  const uint64_t ignored=benchPress.state().ignoredReadings;
  auto reading=benchPressBus.read();const int32_t command=pulses::snapshot().press; // command when this sample was read
  benchPress.update(reading,benchNowUs(),benchAtRestSince(benchPress));
  encOk=benchPress.healthy(benchNowUs());
  if(!encOk){encValid=false;neutral=false;encLast=-1;return;}
  // A single suspect reading is held back by the tracker; keep the command paired with the sample in use.
  if(benchPress.state().ignoredReadings==ignored)encCmdSteps=command;
  encTotal=float(benchPress.state().totalRawDeg);encLast=float(benchPress.state().rawDeg);
}
bool benchHealthy(){return benchSlide.healthy(benchNowUs())&&benchPress.healthy(benchNowUs());}
void benchTrip(const char* reason){
  if(benchFault)return;
  auto faultPose=pulses::snapshot();benchFaultAtUs=benchNowUs();
  benchFaultSlideMm=benchSlide.referenceValid()?faultPose.slide/slideStepsPerMm()-benchSlide.state().measuredDeg*cfg(MM_REV)/360:benchenc::unknown();
  benchFaultPressDeg=encValid?encError():benchenc::unknown();
  benchFault=true;benchFaultReason=reason;
  stopAll();homed=neutral=encValid=false;benchSlide.invalidate();benchSlidePending=false;
  err(String("BENCH stopped: ")+reason+"; inspect, Home and Set neutral again");
}
void benchOnStop(){
  if(busy()||homeState!=H_IDLE||neutralState!=Z_IDLE||songState!=SG_IDLE||pick.isRunning())benchStopSettling=true;
  benchSlidePending=false;
}
void benchOnHome(){
  // Physical Home is the only normal slide-reference acquisition procedure.
  benchHomeSampling=false;benchHomePhase=-1;
  if(benchSlideDirection==0){benchTrip("Home produced no usable slide encoder direction evidence");return;}
  benchSlidePending=true;benchStoppedUs=benchNowUs();
}
void benchOnHomeStart(){
  benchFault=false;benchFaultReason="none";benchSlideDirection=0;
  benchStopSettling=false;
  benchSlidePending=false;benchHomeSampling=false;benchHomePhase=-1;
  benchSlide.configure(benchConfig(true));
  auto initial=benchSlideBus.read();benchSlide.update(initial,benchNowUs());
}
double benchSlideMeasuredMm(){return benchSlide.referenceValid()?benchSlide.state().measuredDeg*cfg(MM_REV)/360:benchenc::unknown();}
benchenc::RestError benchSlideRest(const pulses::Snapshot& s){
  return benchSlide.errorAtRest(s.slide/slideStepsPerMm()*360/cfg(MM_REV),benchStoppedUs,benchNowUs(),20000,!s.running);
}
bool benchAllowSlideCompletion(){
  if(!benchMoveHasSlide||homeState!=H_IDLE)return true;
  if(!benchSlide.referenceValid()){benchTrip("slide reference lost before completion");return false;}
  auto s=pulses::snapshot();auto r=benchSlideRest(s);
  if(!r.valid){if(!benchSlide.healthy(benchNowUs()))benchTrip("slide encoder unavailable at completed move");return false;}
  double mm=r.errorDeg*cfg(MM_REV)/360;
  if(std::abs(mm)>benchSlideToleranceMm()){benchTrip("settled slide shaft error exceeded tolerance");return false;}
  return true;
}
bool benchReady(){
  if(benchFault||!benchHealthy()||!benchSlide.referenceValid()||benchSlidePending){err("BENCH requires both healthy encoders and a completed Home reference");return false;}
  if(benchStopSettling&&!busy()&&homeState==H_IDLE){
    auto s=pulses::snapshot();auto r=benchSlideRest(s);
    if(!r.valid){err("wait for fresh stopped encoder sample before the next command");return false;}
    if(std::abs(r.errorDeg*cfg(MM_REV)/360)>benchSlideToleranceMm()){benchTrip("settled slide shaft error exceeded tolerance");return false;}
    benchStopSettling=false;
  }
  return true;
}
void benchPeriodic(){
  uint64_t now=benchNowUs();
  if(benchLastLoopUs)benchMaximumLoopGapUs=std::max(benchMaximumLoopGapUs,now-benchLastLoopUs);
  benchLastLoopUs=now;
  auto s=pulses::snapshot();
  if(s.running)benchStoppedUs=now;
  else if(benchLastRunning)benchStoppedUs=now;
  benchLastRunning=s.running;
  if(uint32_t(micros()-benchSlidePoll)>=1000||!benchSlide.state().sequence){
    auto limits=benchConfig(true);benchSlide.updateMotionLimits(limits.maximumVelocityDegS,limits.maximumAccelerationDegS2);
    benchSlidePoll=micros();auto reading=benchSlideBus.read();benchSlide.update(reading,benchNowUs(),benchAtRestSince(benchSlide));
    s=pulses::snapshot();
    if(homeState!=H_IDLE&&benchSlide.healthy(benchNowUs())){
      double raw=benchSlide.state().totalRawDeg,command=s.slide/slideStepsPerMm()*360/cfg(MM_REV);
      if(!benchHomeSampling||benchHomePhase!=int(homeState)){
        benchHomeSampling=true;benchHomePhase=int(homeState);benchHomeRaw=raw;benchHomeCommand=command;
      }else if(std::abs(command-benchHomeCommand)>=5&&std::abs(raw-benchHomeRaw)>=2){
        double ratio=std::abs((raw-benchHomeRaw)/(command-benchHomeCommand));
        if(ratio>.25&&ratio<2)benchSlideDirection=(raw-benchHomeRaw)*(command-benchHomeCommand)>0?1:-1;
      }
    }
    if(benchSlidePending&&!s.running&&benchNowUs()-benchStoppedUs>=20000){
      benchSlide.configure(benchConfig(true,benchSlideDirection));
      auto postStopReading=benchSlideBus.read();
      benchSlide.update(postStopReading,benchNowUs());
      if(benchSlide.establishReference(s.slide/slideStepsPerMm()*360/cfg(MM_REV),benchNowUs(),true))benchSlidePending=false;
      else benchTrip("failed post-Home encoder reference");
    }
    BenchTrace t{benchNowUs(),float(s.slide/slideStepsPerMm()),float(benchSlideMeasuredMm()),float(s.press/pressStepsPerDeg()),encValid?encDeg():NAN,uint8_t((s.running?1:0)|(benchSlide.referenceValid()?2:0)|(encValid?4:0))};
    if(!benchFault&&(s.running||benchNowUs()-benchStoppedUs<=100000)){
      benchTrace[benchTraceCount%512]=t;++benchTraceCount;
    }
    if(benchSlide.referenceValid()&&std::isfinite(t.slideMeasured))benchPeakSlideMm=std::max(benchPeakSlideMm,std::abs(double(t.slideCommand-t.slideMeasured)));
    if(encValid)benchPeakPressDeg=std::max(benchPeakPressDeg,double(fabsf(encError())));
  }
  bool axisActuation=busy()||homeState!=H_IDLE||neutralState!=Z_IDLE||songState!=SG_IDLE;
  // The page sends HB every 150 ms. A song stops after 0.5 s without any message
  // (laptop asleep, cable out, page closed or hidden); otherwise after 4 s.
  bool playing=songState!=SG_IDLE;
  if(benchArmed&&millis()-benchLastHostMs>(playing?500u:4000u)){
    benchArmed=false;
    if(playing){songFault("no message from the laptop for 0.5 s (page closed, hidden or cable out)");return;}
    if(axisActuation)benchTrip("host heartbeat lost");else if(pick.isRunning()){pick.stop();motorOn[2]=pick.enabled();}return;
  }
  if(benchArmed&&axisActuation){
    if(!benchSlide.healthy(benchNowUs())||!benchPress.healthy(benchNowUs())){
      bool slide=!benchSlide.healthy(benchNowUs());const auto& state=(slide?benchSlide:benchPress).state();
      if(!benchFault){
        int n=snprintf(benchEncoderFaultDetail,sizeof(benchEncoderFaultDetail),"%s encoder %s; I2C=%u magnet=0x%02x attempts=%u read=%llu us max-gap=%llu us",slide?"slide":"press",state.fault==benchenc::Fault::None?"stale":benchenc::faultName(state.fault),unsigned(state.reading.transportCode),unsigned(state.reading.status),unsigned(state.reading.attempts),(unsigned long long)(state.reading.endUs-state.reading.beginUs),(unsigned long long)state.maximumObservedGapUs);
        bool jump=state.fault==benchenc::Fault::ImplausibleIncrement||state.fault==benchenc::Fault::HalfTurnAmbiguous;
        if(jump&&std::isfinite(state.lastJumpDeg)&&n>0&&size_t(n)<sizeof(benchEncoderFaultDetail))
          snprintf(benchEncoderFaultDetail+n,sizeof(benchEncoderFaultDetail)-n,"; shaft reading jumped %.1f deg in %.1f ms on two readings in a row (limit %.1f deg, raw %u->%u); single bad readings ignored so far=%llu",state.lastJumpDeg,state.lastJumpGapUs/1000.0,state.lastJumpLimitDeg,unsigned(state.lastJumpFromRaw),unsigned(state.lastJumpToRaw),(unsigned long long)state.ignoredReadings);
      }
      benchTrip(benchEncoderFaultDetail);return;
    }
  }
  if(!benchManualPick&&!s.running&&homed&&homeState==H_IDLE&&benchSlide.referenceValid()&&!benchSlidePending){
    auto r=benchSlideRest(s);
    if(r.valid&&std::abs(r.errorDeg*cfg(MM_REV)/360)>benchSlideToleranceMm())benchTrip("settled slide shaft error exceeded tolerance");
  }
  // Report ignored single bad readings (at most every 2 s) so a wiring or
  // interference problem stays visible without stopping the machine.
  if(millis()-benchIgnoredWarnMs>=2000)for(int axis=0;axis<2;++axis){
    const auto& st=(axis?benchPress:benchSlide).state();
    if(st.ignoredReadings==benchIgnoredReported[axis])continue;
    Serial.printf("WARN %s encoder: ignored %llu single bad reading(s) (last jump %.1f deg, raw %u->%u); motion continued\n",axis?"press":"slide",(unsigned long long)(st.ignoredReadings-benchIgnoredReported[axis]),st.lastJumpDeg,unsigned(st.lastJumpFromRaw),unsigned(st.lastJumpToRaw));
    benchIgnoredReported[axis]=st.ignoredReadings;benchIgnoredWarnMs=millis();
  }
}
String benchNumber(double value,int precision=4){return std::isfinite(value)?String(float(value),precision):String("null");}
void benchEncoderJson(bool slide,const pulses::Snapshot& s){
  const auto& tr=slide?benchSlide:benchPress;const auto& st=tr.state();
  bool present=st.reading.transportOk,valid=tr.healthy(benchNowUs());
  bool ref=slide?benchSlide.referenceValid():encValid;
  double cmd=slide?s.slide/slideStepsPerMm():s.press/pressStepsPerDeg();
  double measured=ref&&valid?(slide?benchSlideMeasuredMm():encDeg()):benchenc::unknown();
  double settled=benchenc::unknown();
  if(slide){auto r=benchSlideRest(s);if(r.valid)settled=r.errorDeg*cfg(MM_REV)/360;}
  else if(ref&&valid&&!s.running&&st.reading.beginUs>=benchStoppedUs&&st.reading.beginUs-benchStoppedUs>=20000)settled=cmd-measured;
  Serial.printf("{\"present\":%s,\"magnetValid\":%s,\"referenceValid\":%s,\"commanded\":%s,\"measured\":%s,\"rawError\":%s,\"settledError\":%s,\"sampleUs\":%llu,\"ageUs\":%llu,\"validReason\":\"%s\",\"generation\":%llu,\"rawDeg\":%s,\"i2cAttempts\":%u,\"transportCode\":%u,\"magnetStatus\":%u,\"maxGapUs\":%llu,\"maxReadUs\":%llu,\"ignoredReadings\":%llu,\"uncertaintyKnown\":false}",
    present?"true":"false",st.reading.magnetOk()?"true":"false",ref&&valid?"true":"false",benchNumber(cmd).c_str(),benchNumber(measured).c_str(),benchNumber(cmd-measured).c_str(),benchNumber(settled).c_str(),(unsigned long long)st.nominalTimeUs,(unsigned long long)(benchNowUs()>=st.reading.endUs?benchNowUs()-st.reading.endUs:0),benchenc::faultName(st.fault),(unsigned long long)(st.generation+(slide?0:benchPressReferenceGeneration)),benchNumber(st.rawDeg).c_str(),unsigned(st.reading.attempts),unsigned(st.reading.transportCode),unsigned(st.reading.status),(unsigned long long)st.maximumObservedGapUs,(unsigned long long)st.maximumObservedReadUs,(unsigned long long)st.ignoredReadings);
}
void benchInfo(){
  if(benchSerial.freeSpace()<4096){++benchSerial.droppedWrites;return;}
  auto s=pulses::snapshot();auto d=pulses::diagnostics();
  Serial.printf("B {\"kind\":\"two-string-bowden\",\"sketch\":\"guitar_robot3\",\"protocol\":1,\"string\":%d,",stringId);
  Serial.printf("\"independentPick\":true,\"rawEncoderRead\":true,\"encoderPollUs\":1000,\"bootId\":\"%s\",\"resetReason\":\"%s\",\"uptimeMs\":%lu,\"armed\":%s,\"storageOk\":%s,\"fault\":%s,\"faultReason\":\"%s\",\"faultAtUs\":%llu,\"faultSlideErrorMm\":%s,\"faultPressErrorDeg\":%s,\"slideEncoder\":",benchBootId,benchResetReason(),(unsigned long)millis(),benchArmed?"true":"false",benchStorageOk?"true":"false",benchFault?"true":"false",benchFaultReason,(unsigned long long)benchFaultAtUs,benchNumber(benchFaultSlideMm).c_str(),benchNumber(benchFaultPressDeg).c_str());
  benchEncoderJson(true,s);Serial.printf(",\"pressEncoder\":");benchEncoderJson(false,s);
  Serial.printf(",\"diagnostics\":{\"maxLoopGapUs\":%llu,\"maxFeedGapUs\":%lu,\"maxFeedRuntimeUs\":%lu,\"feedCalls\":%lu,\"acceptedModelUs\":%lu,\"elapsedMoveUs\":%lu,\"queueEntries\":[%u,%u],\"stopTimedOut\":%s,\"droppedWrites\":%lu,\"truncatedWrites\":%lu,\"peakMovingSlideMm\":%s,\"peakMovingPressDeg\":%s,\"traceSamples\":%lu,\"traceCapacity\":512,\"movingErrorsUnaligned\":true}}\n",
    (unsigned long long)benchMaximumLoopGapUs,(unsigned long)d.maxServiceGapUs,(unsigned long)d.maxFeedRuntimeUs,(unsigned long)d.feedCalls,(unsigned long)d.acceptedThroughUs,(unsigned long)d.elapsedMoveUs,d.queueEntries[0],d.queueEntries[1],d.stopTimedOut?"true":"false",(unsigned long)benchSerial.droppedWrites,(unsigned long)benchSerial.truncatedWrites,benchNumber(benchPeakSlideMm).c_str(),benchNumber(benchPeakPressDeg).c_str(),(unsigned long)benchTraceCount);
}
bool benchUnwrap(char*& line,bool& authenticated){
  authenticated=false;
  if(strncmp(line,"BENCHDO ",8))return true;
  char* token=line+8;char* boundary=strchr(token,' ');
  if(!boundary){err("bench command envelope missing payload");return false;}
  *boundary=0;
  if(!benchArmed||strcmp(token,benchBootId)){err("bench command token mismatch or session unarmed");return false;}
  line=boundary+1;while(*line==' '||*line=='\t')++line;
  if(!*line){err("bench command payload missing");return false;}
  authenticated=true;return true;
}
bool benchHandle(const char* cmd,const char* a,const char* b,const char* extra,bool authenticated){
  if(!strcmp(cmd,"BENCH")){if(a||b||extra){err("BENCH takes no arguments");return true;}benchLastHostMs=millis();benchInfo();return true;}
  if(!strcmp(cmd,"READENC")){
    if(!a||b||extra||(strcmp(a,"SLIDE")&&strcmp(a,"PRESS"))){err("READENC SLIDE or READENC PRESS");return true;}
    if(!exclusiveIdle()||pick.isRunning()){err("raw encoder read requires stopped mechanisms; no movement requested");return true;}
    bool slide=!strcmp(a,"SLIDE");auto reading=slide?benchSlideBus.read():benchPressBus.read();
    bool rawValid=reading.transportOk&&reading.raw<4096;
    Serial.printf("E {\"axis\":\"%s\",\"transportOk\":%s,\"magnetValid\":%s,\"magnetDetected\":%s,\"magnetTooWeak\":%s,\"magnetTooStrong\":%s,\"rawCount\":%s,\"rawDeg\":%s,\"readUs\":%llu}\n",
      slide?"slide":"press",reading.transportOk?"true":"false",reading.magnetOk()?"true":"false",reading.magnetDetected()?"true":"false",reading.magnetTooWeak()?"true":"false",reading.magnetTooStrong()?"true":"false",
      rawValid?String(reading.raw).c_str():"null",benchNumber(rawValid?reading.raw*benchenc::kCountDeg:benchenc::unknown()).c_str(),
      (unsigned long long)(reading.endUs>=reading.beginUs?reading.endUs-reading.beginUs:0));return true;
  }
  if(!strcmp(cmd,"BENCHARM")){
    if(!a||b||extra||strcmp(a,benchBootId)){err("bench boot token mismatch");return true;}
    if(!benchStorageOk){err("bench storage unavailable");return true;}
    benchArmed=true;benchLastHostMs=millis();Serial.printf("OK bench armed %s\n",benchBootId);return true;
  }
  if(!strcmp(cmd,"BENCHTRACE")){
    if(!exclusiveIdle()){err("trace export requires idle");return true;}
    if(benchSerial.freeSpace()<4096){++benchSerial.droppedWrites;return true;}
    unsigned start=a?strtoul(a,nullptr,10):0;unsigned first=benchTraceCount>512?benchTraceCount-512:0;
    if(start<first)start=first;
    Serial.printf("T {\"bootId\":\"%s\",\"first\":%u,\"end\":%lu,\"start\":%u,\"truncated\":%s,\"samples\":[",benchBootId,first,(unsigned long)benchTraceCount,start,first?"true":"false");
    for(unsigned k=start;k<benchTraceCount&&k<start+8;++k){const auto&t=benchTrace[k%512];Serial.printf("%s[%llu,%s,%s,%s,%s,%u]",k==start?"":",",(unsigned long long)t.us,benchNumber(t.slideCommand).c_str(),benchNumber(t.slideMeasured).c_str(),benchNumber(t.pressCommand).c_str(),benchNumber(t.pressMeasured).c_str(),t.flags);}
    Serial.printf("]}\n");return true;
  }
  if(!strcmp(cmd,"STOP")||!strcmp(cmd,"HB")||!strcmp(cmd,"STRING")||!strcmp(cmd,"STATE")||!strcmp(cmd,"CFG")||!strcmp(cmd,"FRETS")||!strcmp(cmd,"SONGS")||!strcmp(cmd,"PING")||!strcmp(cmd,"SYNC"))return false;
  if((!strcmp(cmd,"ENALL")&&a&&!strcmp(a,"0"))||(!strcmp(cmd,"EN")&&b&&!strcmp(b,"0")))return false;
  if(!benchArmed||!authenticated){err("separate bench page and BENCHDO session envelope required");return true;}
  bool servoCommand=!strcmp(cmd,"PLUCK")||!strcmp(cmd,"PICKPOS")||
    (!strcmp(cmd,"JOG")&&a&&!strcmp(a,"2"))||(!strcmp(cmd,"EN")&&a&&!strcmp(a,"2"))||
    (!strcmp(cmd,"SET")&&a&&(!strcmp(a,"pickPos1")||!strcmp(a,"pickPos2")||!strcmp(a,"pickSpeed")||!strcmp(a,"pickFast")||!strcmp(a,"servoRange")));
  if(servoCommand){
    if(!exclusiveIdle()){err("stop the song or stepper move before manual pick control");return true;}
    benchLastHostMs=millis();benchManualPick=true;return false;
  }
  bool movingCommand=!strcmp(cmd,"HOME")||!strcmp(cmd,"WIND")||!strcmp(cmd,"GOTO")||!strcmp(cmd,"FRET")||!strcmp(cmd,"JOG")||!strcmp(cmd,"NEUTRAL")||!strcmp(cmd,"PRESS")||!strcmp(cmd,"PRESSTO")||!strcmp(cmd,"TOUCH")||!strcmp(cmd,"PLUCK")||!strcmp(cmd,"PLAY")||!strcmp(cmd,"ARM")||!strcmp(cmd,"MOTIONBEGIN");
  if(movingCommand)benchManualPick=false;
  if(movingCommand&&!benchHealthy()){err("both encoder samples must be healthy before movement");return true;}
  benchLastHostMs=millis();
  if(benchFault&&strcmp(cmd,"HOME")&&strcmp(cmd,"EN")&&strcmp(cmd,"ENALL")&&strcmp(cmd,"SET")){err("bench fault requires Home and Set neutral");return true;}
  return false;
}
