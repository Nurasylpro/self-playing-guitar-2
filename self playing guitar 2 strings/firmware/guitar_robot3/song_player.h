// Included inside namespace guitar, after the shared motion planner and pluck().
// An absolute performance clock; release -> travel -> press -> settle, with open-string lookahead.
float songMoveTime(const Move& from, const Move& to) {
  // The bench waits for a post-stop slide sample before permitting pressing.
  return moveTime(from,to,false,cfg(SONG_SPEED)/100,cfg(SONG_PROFILE))+(from.slide!=to.slide?.024f:0);
}
float pickTimeMs() {
  float d=fabsf(cfg(PICK2)-cfg(PICK1));
  return 1000*(cfg(PICK_FAST)?PickServo::fullSpeedTime(d):PickServo::swingTime(d,cfg(PICK_SPEED)));
}
// Touch mute: from one fretted note to the next the finger only rises to Touch
// (resting on the string, which stops it ringing) and slides there. It lifts
// fully only before an open-string note, which must ring. Touch is used when it
// is set (not 0) and lies between Neutral and the press depth.
float songRestDeg(int prevFret,int nextFret){
  float t=cfg(TOUCH_DEG),p=pressAt(nextFret);
  return prevFret>0&&nextFret>0&&t*p>0&&fabsf(t)<fabsf(p)?t:0;
}
float preparedTime(Move from,int fret,float rest=0) {
  Move moves[BATCH_CAP];int n;
  if(!fret){moves[0]={from.slide,ropeSteps(from.slide/slideStepsPerMm(),0),ABSOLUTE};n=1;}
  else {
    n=planGoto(from,fretMm[fret],moves,rest);
    Move p=moves[n-1];p.press=ropeSteps(p.slide/slideStepsPerMm(),pressAt(fret));moves[n++]=p;
  }
  float t=0;
  for(int i=0;i<n;++i){t+=songMoveTime(from,moves[i]);from=moves[i];}
  return t+0.012f+(fret?cfg(SETTLE)/1000:0);
}
float pressOnlyTime(int fret,float rest=0) {
  int32_t s=lroundf(fretMm[fret]*slideStepsPerMm());
  Move a{s,ropeSteps(s/slideStepsPerMm(),rest),ABSOLUTE},b=a;
  b.press=ropeSteps(s/slideStepsPerMm(),pressAt(fret));
  return songMoveTime(a,b)+0.012f+cfg(SETTLE)/1000;
}
float prepBudgetMs(float seconds){return seconds>0?seconds*1150+25:0;}
void phase(const char* name) {
  songPhase=name;
  Serial.printf("T %d|%s|%lu|%lu\n",songIdx,name,(unsigned long)millis(),(unsigned long)tNext);
}
float gateOf(const Note& note){return note.gate>0?std::max(.1f,std::min(1.0f,note.gate)):cfg(SONG_GATE)/100;}
float writtenMs(const Note& note,float bpm){return note.beats*60000/bpm;}
// false (in use): each note keeps sounding. The finger stays pressed until the last moment
// that still leaves time to lift, travel to the next note's fret (rests are skipped) and
// press there just before that note's beat. The last note rings for its written length.
// true: move on right after each pluck and press the next fret at once (notes sound short).
constexpr bool SONG_MOVE_EARLY = false;
// How long (ms) a fretted last note stays pressed after its pluck, at least.
constexpr float SONG_FINAL_HOLD_MS = 2000;
float minimumHold(const Note& note,float bpm){
  if(SONG_MOVE_EARLY)return pickTimeMs()+10; // only long enough for the pick to finish
  return std::max(pickTimeMs()+10,std::min(cfg(SONG_HOLD),writtenMs(note,bpm)*gateOf(note)));
}
// Same fret twice in a row (even with a rest between): the finger stays pressed and only
// the pick plays again. No lift and re-press. Set true to bring back the re-press for
// detached notes (hold below 100% or a rest before the repeat).
constexpr bool SONG_REPRESS_SAME_FRET = false;
bool cycleFor(const Note& prev,int next){return SONG_REPRESS_SAME_FRET&&prev.fret>0&&prev.fret==next&&(gateOf(prev)<.999f||prev.gapBeats>0);}
// Build the shortest feasible per-note intervals at a base BPM. Score and added gaps stay separate.
bool buildIntervals(const SongInfo& info,float bpm){
  float mm=slideMm(),largestRatio=0;bool fits=true;scheduleTooLong=false;limitingNote=-1;limitingPrepMs=0;
  for(int i=0;i<info.len;++i)songSlots[i]=songNominalSlots[i]=(info.notes[i].beats+info.notes[i].gapBeats)*60000/bpm;
  auto require=[&](int index,float need,int note){
    float ratio=need/std::max(1.0f,songNominalSlots[index]);
    if(ratio>largestRatio){largestRatio=ratio;limitingNote=note;limitingPrepMs=need;}
    if(need>songNominalSlots[index]+.01f)fits=false;
    songSlots[index]=std::max(songSlots[index],need);
    if(need>120000)scheduleTooLong=true;
  };
  for(int i=0;i<info.len;++i)require(i,pickTimeMs()+15,i);
  if(info.notes[0].fret)mm=fretMm[info.notes[0].fret];
  for(int j=1;j<info.len;++j){
    int prev=info.notes[j-1].fret,next=info.notes[j].fret;
    float hold=minimumHold(info.notes[j-1],bpm);
    if(prev==next&&!cycleFor(info.notes[j-1],next))continue;
    int32_t s=lroundf(mm*slideStepsPerMm());
    Move from{s,ropeSteps(s/slideStepsPerMm(),prev?pressAt(prev):0),ABSOLUTE};
    if(prev==0&&next>0){
      require(j-1,hold+prepBudgetMs(pressOnlyTime(next)),j);
      int first=j-1;float available=0;
      while(first>=0&&info.notes[first].fret==0){available+=songSlots[first];--first;}
      float need=pickTimeMs()+prepBudgetMs(preparedTime(from,next));
      if(need>available+.01f)require(j-1,songSlots[j-1]+need-available,j);
    }else require(j-1,hold+prepBudgetMs(preparedTime(from,next,songRestDeg(prev,next))),j);
    if(next)mm=fretMm[next];
  }
  return fits&&!scheduleTooLong;
}
float calculateTempo(const SongInfo& info){
  if(info.len>MAX_SONG_NOTES||!buildIntervals(info,1))return 0;
  if(buildIntervals(info,600))return 600;
  float low=1,high=600;
  for(int i=0;i<17;++i){float mid=(low+high)/2;if(buildIntervals(info,mid))low=mid;else high=mid;}
  return floorf(low*10)/10;
}
bool prepareSchedule(const SongInfo& info,float request){
  if(info.len>MAX_SONG_NOTES){err("song has too many notes");return false;}
  // A synced (two-string) song never adds gaps: each string would add different ones.
  bool spacing=cfg(SONG_SPACING)&&!songStrict;
  limitBpm=calculateTempo(info);songBpm=spacing?request:std::min(request,limitBpm);
  if(songBpm<1){err("motion limits cannot sustain this song");return false;}
  bool fits=buildIntervals(info,songBpm);
  if(scheduleTooLong||(!spacing&&!fits)){err("a transition needs over two minutes or cannot fit; check motion settings");return false;}
  if(preparedTime(planned(),info.notes[0].fret)>120){err("initial positioning is too slow; check motion settings");return false;}
  double total=0,added=0;songGapCount=0;
  for(int i=0;i<info.len;++i){
    total+=songSlots[i];
    float extra=songSlots[i]-songNominalSlots[i];if(extra>2){added+=extra;++songGapCount;}
  }
  songTotalMs=uint32_t(ceil(total));songAddedMs=uint32_t(llround(added));
  return true;
}
void reportPlan(int n,float request,float effective){
  Serial.printf("R %d|%.2f|%.2f|%.2f|%d|%.1f|%.0f|%.0f|%c|%d|%lu|%lu|%.0f|%s\n",n,request,effective,limitBpm,limitingNote,limitingPrepMs,cfg(SONG_SPEED),cfg(SONG_HOLD),cfg(SONG_SPACING)?'A':'S',songGapCount,(unsigned long)songAddedMs,(unsigned long)songTotalMs,cfg(SONG_RAMP),cfg(SONG_PROFILE)?"smooth cruise":"quintic");
}
void recordEncoderFault(float limit,uint32_t duration){
  encoderFaultValid=encOk&&encValid;
  if(!encoderFaultValid)return;
  encoderFaultError=encError();encoderFaultCommand=encCmdSteps/pressStepsPerDeg();encoderFaultMeasured=encDeg();
  Serial.printf("DFENC %.2f|%.2f|%.2f|%d|%s|%d|%lu|%.1f|%lu\n",encoderFaultError,encoderFaultCommand,encoderFaultMeasured,busy(),songPhase,songState==SG_IDLE?-1:songIdx,(unsigned long)millis(),limit,(unsigned long)duration);
}
void songFault(const String& message,bool reference=false,float limit=0,uint32_t duration=0){
  if(reference)recordEncoderFault(limit,duration);
  Serial.printf("DFAULT %d|%s|%lu|%s\n",songIdx,songPhase,(unsigned long)millis(),message.c_str());
  stopAll();
  if(reference){neutral=encValid=false;}
  err("song stopped: "+message);
}
void encoderAlert(int band,float e){
  if(band>encoderBand||fabsf(e)>fabsf(encoderAlertError))encoderAlertError=e;
  for(int level=encoderBand+1;level<=band;++level){
    Serial.printf("ALERT encoder %d|%.2f|%s|%d|%lu\n",level*10,e,songPhase,songIdx,(unsigned long)millis());
    Serial.printf("E %d|%.2f|%s|%d|%lu\n",level*10,e,songPhase,songIdx,(unsigned long)millis());
  }
  encoderBand=std::max(encoderBand,band);
}
bool songPositionCheck(float maxError){
  if(!encOk||!encValid){songFault("encoder reference lost; Set neutral before playback",true);return false;}
  if(fabsf(encError())>=maxError){float e=encError();encoderAlert(fabsf(e)>=30?3:fabsf(e)>=20?2:1,e);songFault("shaft did not reach the released/pressed position; check rope and Set neutral",true,maxError);return false;}
  return true;
}
float prepTime(int fret) {
  if(fret==heldFret&&(songIdx<1||!cycleFor(song[songIdx-1],fret)))return 0;
  if(fret>0&&backgroundFret==fret&&(backgroundPending||backgroundMoving))return pressOnlyTime(fret);
  return preparedTime(planned(),fret,songRestDeg(heldFret,fret));
}
void prepNote(int fret){
  if(fret==heldFret&&(songIdx<1||!cycleFor(song[songIdx-1],fret))){songState=SG_READY;return;}
  songRest=songRestDeg(heldFret,fret);
  releaseObserved=false;fingerTo(songRest);phase(songRest?"release to touch":"release");songState=SG_MOVE;
}
void beginSongPress(int fret){
  fingerTo(pressAt(fret));phase("press");songState=SG_PRESS;
}
void waitSongPress(int fret){
  if(SONG_MOVE_EARLY){beginSongPress(fret);return;} // press now, be ready well before the beat
  if(beatStarted&&int32_t(millis()-(tNext-uint32_t(prepBudgetMs(pressOnlyTime(fret,songRest)))))<0){phase("wait to press");songState=SG_PRESS_WAIT;}
  else beginSongPress(fret);
}
void songTick(){
  if(songState==SG_IDLE)return;
  uint32_t now=millis();
  if(beatStarted&&songIdx<songLen&&int32_t(now-tNext)>25){songFault("beat deadline missed; playback halted instead of changing the rhythm");return;}
  if(backgroundPending&&!pick.isRunning()&&!busy()){
    enqueueGoto(fretMm[backgroundFret]);backgroundPending=false;backgroundMoving=true;phase("open slide");
  }
  if(backgroundMoving&&!busy())backgroundMoving=false;
  int f=song[std::min(songIdx,songLen-1)].fret;
  switch(songState){
    case SG_WAIT:
      if(int32_t(now-tPrep)>=0&&!pick.isRunning()&&(songIdx==0||now-lastPluckAt>=minimumHold(song[songIdx-1],songBpm)))prepNote(f);
      break;
    case SG_MOVE:
      if(busy()||backgroundPending)break;
      if(!releaseObserved){releaseObserved=true;releaseAt=now;break;}
      if(now-releaseAt<12)break;
      if(!songPositionCheck(10))return;
      if(!f){heldFret=0;phase("ready");songState=SG_READY;}
      else if(fabsf(slideMm()-fretMm[f])<0.06f)waitSongPress(f);
      else{enqueueGoto(fretMm[f],NAN,songRest);phase("slide");songState=SG_SLIDE;}
      break;
    case SG_SLIDE:
      if(busy())break;
      if(fabsf(offsetDeg()-songRest)>0.6f||!songPositionCheck(10)){if(songState!=SG_IDLE)songFault("finger was not released after carriage movement",true);return;}
      waitSongPress(f);break;
    case SG_PRESS_WAIT:
      if(int32_t(now-(tNext-uint32_t(prepBudgetMs(pressOnlyTime(f,songRest)))))>=0){if(!songPositionCheck(10))return;beginSongPress(f);}break;
    case SG_PRESS:
      if(!busy()){tSettle=now;phase("settle");songState=SG_SETTLE;}break;
    case SG_SETTLE:
      if(now-tSettle<cfg(SETTLE))break;
      if(!songPositionCheck(20))return;
      heldFret=f;phase("ready");songState=SG_READY;break;
    case SG_READY:{
      if(!beatStarted){
        if(songSync){
          // First note is ready: tell the page, then wait for the shared start pulse.
          if(!syncReady){syncReady=true;syncReadyAt=now;Serial.printf("OK sync ready string %d\n",stringId);}
          if(!syncStarted){
            if(now-syncReadyAt>SYNC_WAIT_MS)songFault("no start pulse within 30 s; check the sync wire (D25 to D25 and GND)");
            break;
          }
          songEpoch=syncStartMs+SYNC_LEAD_MS;
        }else songEpoch=now+SYNC_LEAD_MS;
        songElapsedMs=songLeadMs;tNext=songEpoch+uint32_t(llround(songElapsedMs));beatStarted=true;songBeats=0;
      }
      if(int32_t(now-tNext)<0||pick.isRunning()||(f>0&&busy()))break;
      if(!songPositionCheck(20))return;
      lateLast=int32_t(now-tNext);lateMax=std::max(lateMax,lateLast);
      pluck();lastPluckAt=now;
      int played=songIdx;uint32_t due=tNext;
      songBeats+=song[played].beats;songElapsedMs+=songSlots[played];
      tNext=songEpoch+uint32_t(llround(songElapsedMs));++songIdx;
      if(f==0&&backgroundFret==0){
        for(int k=songIdx;k<songLen;++k)if(song[k].fret>0){backgroundFret=song[k].fret;backgroundPending=true;break;}
      }
      if(f>0)backgroundFret=0;
      bool last=songIdx>=songLen;
      float budget=last?0:prepBudgetMs(prepTime(song[songIdx].fret));
      bool change=last||prepTime(song[songIdx].fret)>0;
      float desired=writtenMs(song[played],songBpm)*gateOf(song[played]);
      float hold=(SONG_MOVE_EARLY&&!last)?minimumHold(song[played],songBpm):change?std::max(minimumHold(song[played],songBpm),std::min(desired,songSlots[played]-budget)):songSlots[played];
      Serial.printf("N %d|%d|%ld|%lu|%lu|%.2f|%.1f|%.1f|%.1f\n",played,f,long(lateLast),(unsigned long)due,(unsigned long)now,noteEncoderPeak,songSlots[played],songNominalSlots[played],hold);noteEncoderPeak=0;
      if(last){
        // Last note fretted: keep the finger pressed at least SONG_FINAL_HOLD_MS after the pluck
        // so it rings out. A longer written last note keeps its full length. Open notes just ring.
        if(f>0)hold=std::max(hold,SONG_FINAL_HOLD_MS);
        finalReleaseAt=due+uint32_t(ceilf(hold));songState=SG_END;break;
      }
      tPrep=change?due+uint32_t(ceilf(hold)):tNext;
      songState=SG_WAIT;break;
    }
    case SG_END:
      if(int32_t(now-finalReleaseAt)<0)break;
      // Last note fretted: rest on the string first so the lift does not sound the open string.
      songRest=songRestDeg(heldFret,heldFret);
      if(songRest){releaseObserved=false;fingerTo(songRest);phase("final touch");songState=SG_MUTE;}
      else{fingerTo(0);heldFret=-1;phase("final release");songState=SG_RELEASE;}
      break;
    case SG_MUTE:
      if(busy())break;
      if(!releaseObserved){releaseObserved=true;releaseAt=now;break;}
      if(now-releaseAt<150)break;
      fingerTo(0);heldFret=-1;phase("final release");songState=SG_RELEASE;break;
    case SG_RELEASE:
      if(!busy()&&!pick.isRunning()&&int32_t(now-tNext)>=0){
        songState=SG_IDLE;songPhase="idle";
        Serial.printf("DONE %d|%ld|%.2f|%lu\n",songNum,long(lateMax),songEncoderPeak,(unsigned long)now);
        ok("song finished, latest note "+String(lateMax)+" ms late");
      }break;
    default:break;
  }
}

// Sampled after each 4 ms encoder update; alerts are independent of browser polling.
void encoderGuardTick(){
  if(benchManualPick&&songState==SG_IDLE&&!busy())return;
  if(!neutral||neutralState!=Z_IDLE)return;
  if(!encOk||!encValid){if(songState!=SG_IDLE)songFault("encoder communication/reference lost",true);return;}
  float e=encError(),a=fabsf(e);
  if(songState!=SG_IDLE){songEncoderPeak=std::max(songEncoderPeak,a);noteEncoderPeak=std::max(noteEncoderPeak,a);}
  int band=a>=30?3:a>=20?2:a>=10?1:0;
  bool playing=songState!=SG_IDLE,moving=playing&&busy();
  float limit=moving?cfg(ENC_MOVE_DEG):playing?20:30;
  // A moving warning is not evidence of permanent position loss. Completed moves
  // still have strict release/press checks, and 90 degrees remains an emergency limit.
  int danger=moving?(a>=90?3:a>=limit?2:0):a>=limit?1:0;
  uint32_t duration=danger==2?uint32_t(cfg(ENC_MOVE_MS)):20;
  if(danger==3)limit=90;
  if(danger!=encoderCandidate){encoderCandidate=danger;encoderBandSince=millis();}
  if(a<8&&encoderBand){
    Serial.printf("E 0|%.2f|%s|%d|%lu\n",e,songPhase,songIdx,(unsigned long)millis());encoderBand=0;
  }
  if(!band)return;
  encoderAlert(band,e);
  if(danger&&millis()-encoderBandSince>=duration){
    if(playing)songFault(moving?"moving encoder error exceeded "+String(limit,1)+" deg for "+String(duration)+" ms":"encoder error remained over 20 deg after movement",true,limit,duration);
    else{recordEncoderFault(30,20);stopAll();neutral=encValid=false;err("encoder error over 30 deg: stopped; inspect mechanics and Set neutral");}
  }
}
