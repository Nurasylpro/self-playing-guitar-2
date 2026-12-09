// Runs the ACTUAL controller and pulse ISR against deterministic Arduino/flash/I2C stubs.
#include "Arduino.h"
#include "Preferences.h"
#include "Wire.h"
#include <cassert>
#include <iostream>
#include <vector>
#include "../firmware/guitar_robot/controller.cpp"

TestSerial Serial;
TestWire Wire;
uint64_t testUs = 0;
void (*testTimer)() = nullptr;
bool testEncoderOnline = true;
int pins[40] = {};
int32_t physicalSlide = 2000, physicalPress = 0;
int switchMode = 0; // 0 physical, 1 stuck open, 2 stuck closed
float encoderBias = 0;
bool skipPress = false, watchLift = false;
bool watchSongSequence = false;
int32_t minSlide = 0, maxSlide = 0;
uint64_t lastStepUs[2] = {}, minStepGap[2] = {UINT64_MAX, UINT64_MAX};
std::vector<int> noteFrets;
uint32_t millis() { return uint32_t(testUs / 1000); }
uint32_t micros() { return uint32_t(testUs); }
void pinMode(int, int) {}
int digitalRead(int pin) {
  if (pin == 13) return switchMode == 1 ? HIGH : switchMode == 2 ? LOW : physicalSlide <= 0 ? LOW : HIGH;
  return pins[pin];
}
void digitalWrite(int pin, int value) {
  bool rise = value == HIGH && pins[pin] == LOW;
  pins[pin] = value;
  if (!rise || (pin != 32 && pin != 18)) return;
  if(watchSongSequence&&pin==18&&(guitar::songState==guitar::SG_MOVE||guitar::songState==guitar::SG_PRESS)){
    assert(!guitar::pick.isRunning());
    if(guitar::songState==guitar::SG_PRESS)assert(guitar::activeMove.slide==pulses::snapshot().slide);
  }
  int axis = pin == 32 ? 0 : 1;
  if (lastStepUs[axis]) minStepGap[axis] = std::min(minStepGap[axis], testUs - lastStepUs[axis]);
  lastStepUs[axis] = testUs;
  if (pin == 32) {
    physicalSlide += pins[33] == LOW ? 1 : -1;
    if (watchLift) {
      // Allow two quantization steps across the synchronized pair's pulse edges.
      float off = guitar::offsetDeg();
      assert(std::fabs(off) < 0.7f);
    }
  } else if (!skipPress) physicalPress += pins[19] == HIGH ? 1 : -1;
}
void delayMicroseconds(uint32_t) {} // advancing is controlled by the deterministic timer below
float testEncoderAngle() { return 100 + physicalPress * 360.0f / 1600 + encoderBias; }

void command(const std::string& s) {
  for (char c : s + "\n") Serial.input.push_back(c);
  guitarLoop();
  while (!Serial.input.empty()) guitarLoop();
}
void advance(uint32_t milliseconds) {
  uint64_t until = testUs + uint64_t(milliseconds) * 1000;
  for (; testUs < until; testUs += 50) {
    if (testTimer) testTimer();
    if (!(testUs % 500)) guitarLoop();
  }
  guitarLoop();
}
void untilIdle(uint32_t timeout = 120000) {
  uint64_t until = testUs + uint64_t(timeout) * 1000;
  do {
    advance(1);
    assert(testUs < until);
  } while (!guitar::exclusiveIdle());
}
void ready() {
  guitarSetup(); command("HOME"); untilIdle();
  assert(guitar::homed && !guitar::neutral);
  assert(std::fabs(guitar::slideMm()) < 0.001f);
  command("NEUTRAL"); untilIdle();
  assert(guitar::neutral && guitar::encValid);
  assert(std::fabs(guitar::encError()) < 0.2f);
}
void expectError(const std::string& c) {
  Serial.output.clear(); command(c); assert(Serial.output.find("ERR ") != std::string::npos);
}

int main(int argc, char** argv) {
  assert(argc == 2); std::string test = argv[1];
  if (test == "migration") {
    Preferences::storage["guitar"] = {{"mmPerRev",40},{"slidePPR",3200},{"pressRev",1},{"pickPos1",77},{"pickPos2",111}};
    Preferences::storage["frets"] = {{"2",-8000},{"3",INT32_MAX},{"4",-12000}};
    Preferences::storage["fdepth"] = {{"2",37.5}};
    Preferences::storage["trim"] = {{"2",4.5}};
    guitarSetup();
    assert(guitar::fretMm[2] == 100 && guitar::fretMm[4] == 150 && isnan(guitar::fretMm[3]));
    assert(guitar::fretPress[2] == 37.5f && guitar::trimAt(100) == 4.5f);
    assert(guitar::cfg(guitar::PRESS_REV) == 1 && guitar::cfg(guitar::PICK1) == 77 && guitar::cfg(guitar::PICK2) == 111);
    command("SETFRETMM 2"); guitar::loadSettings(); assert(isnan(guitar::fretMm[2]));
    assert(Preferences::storage["frets"]["2"] == -8000);
  } else if (test == "modern_storage") {
    Preferences::storage["guitar"] = {{"spoolMm",21},{"pressRev",0},{"touchDeg",12.5}};
    Preferences::storage["frets"] = {{"2",-4000}};
    Preferences::storage["fretmm"] = {{"2",NAN},{"4",155.6}};
    Preferences::storage["fdepth"] = {{"4",44.4}};
    guitarSetup();
    assert(isnan(guitar::fretMm[2]) && std::fabs(guitar::fretMm[4]-155.6f)<0.001f);
    assert(guitar::fretPress[4] == 44.4f && guitar::cfg(guitar::PRESS_REV) == 0);
    assert(guitar::cfg(guitar::TOUCH_DEG) == 12.5f && guitar::cfg(guitar::SPOOL) == 21);
  } else if (test == "homing_faults") {
    guitarSetup(); switchMode = 1; command("HOME"); untilIdle(); assert(!guitar::homed);
    assert(Serial.output.find("no home switch") != std::string::npos);
    switchMode = 2; command("HOME"); untilIdle(); assert(!guitar::homed);
    assert(Serial.output.find("stays pressed") != std::string::npos);
    switchMode = 0; command("HOME"); advance(10); command("STOP");
    auto p = pulses::snapshot(); advance(500); assert(!guitar::homed && pulses::snapshot().slide == p.slide);
  } else if (test == "protocol") {
    ready();
    for (const char* c : {"GOTO nan","GOTO 3junk","GOTO","PRESS","PRESS 3","EN 9 1","ENALL 2", "SET pressSpeed 0",
      "SET spoolMm inf", "SET slideRev .2", "FPRESS 2 nan", "SETFRETMM 2 inf", "PLAY 1 wat", "GOTO 1 2", "WIND 1001", "PICKPOS 3"}) expectError(c);
    assert(!guitar::busy()); assert(guitar::cfg(guitar::PRESS_SPEED) == 360);
    expectError(std::string(140,'X') + "GOTO 100"); assert(!guitar::busy());
    command("CFG"); command("FRETS"); command("SONGS"); command("STATE");
    assert(Serial.output.find("CEND") != std::string::npos && Serial.output.find("FEND") != std::string::npos && Serial.output.find("GEND") != std::string::npos);
    std::cout << Serial.output;
  } else if (test == "synchronization") {
    ready(); command("SET pressSpeed 90"); command("SETFRETMM 2 40"); command("SETFRETMM 4 100");
    guitar::fretTrim[2] = 3; guitar::fretTrim[4] = 7; guitar::rebuildTrims();
    lastStepUs[0] = lastStepUs[1] = 0;
    minStepGap[0] = minStepGap[1] = UINT64_MAX;
    watchLift = true;
    command("GOTO 250"); untilIdle();
    assert(std::fabs(guitar::slideMm()-250)<0.001f && std::fabs(guitar::offsetDeg())<0.3f);
    command("GOTO 0"); untilIdle(); watchLift = false;
    assert(minStepGap[1] >= 2400); // <=400 steps/s at 90 deg/s; allow 50 us tick quantization
    assert(std::fabs(guitar::encError())<0.5f);
  } else if (test == "manual_calibration") {
    ready(); command("SETFRETMM 2 100"); command("FPRESS 2 51.3");
    command("FRET 2"); command("PRESS 1"); untilIdle(); assert(std::fabs(guitar::offsetDeg()-51.3f)<0.3f);
    command("PRESSTO 60"); untilIdle(); command("FPRESS 2 60");
    watchLift = true; command("GOTO 120"); untilIdle(); watchLift = false; // starts with the finger pressed
    command("FRET 2 60"); untilIdle(); assert(std::fabs(guitar::offsetDeg()-60)<0.3f);
    command("CAP touchDeg"); assert(std::fabs(guitar::cfg(guitar::TOUCH_DEG)-60)<0.3f);
    command("PRESS 0"); untilIdle(); command("PRESS 2"); untilIdle(); assert(std::fabs(guitar::offsetDeg()-60)<0.3f);
    command("FRET 0"); untilIdle(); assert(std::fabs(guitar::slideMm()-100)<0.1f && std::fabs(guitar::offsetDeg())<0.3f);
    command("WIND 2"); untilIdle(); assert(std::fabs(guitar::offsetDeg())<0.3f && std::fabs(guitar::encError())<0.5f);
    command("NEUTRAL"); untilIdle(); command("HOME"); untilIdle();
    assert(guitar::homed && guitar::neutral && std::fabs(guitar::offsetDeg())<0.3f);
    command("PLUCK"); advance(200); assert(guitar::pick.target()==100);
    command("PLUCK"); advance(200); assert(guitar::pick.target()==80);
  } else if (test == "stop") {
    ready(); command("GOTO 250"); advance(1000); command("STOP");
    auto s=pulses::snapshot(); advance(1000); assert(pulses::snapshot().slide==s.slide && pulses::snapshot().press==s.press);
    command("WIND 10"); advance(100); command("STOP");
    auto p=pulses::snapshot(); advance(1000); assert(pulses::snapshot().press==p.press && !guitar::busy());
    assert(std::fabs(guitar::encError())<0.5f);
    guitar::encSign=0; guitar::encValid=false;
    command("NEUTRAL"); advance(50); command("STOP"); auto z=pulses::snapshot(); advance(1000);
    assert(!guitar::neutral && pulses::snapshot().press==z.press);
  } else if (test == "encoder") {
    ready(); unsigned writes=Preferences::writes;
    encoderBias=-5; advance(2000); assert(std::fabs(guitar::encError())<0.5f);
    assert(Preferences::writes==writes);
    command("PRESSTO 30"); untilIdle(); int32_t p=pulses::snapshot().press;
    encoderBias-=5; advance(1000); assert(pulses::snapshot().press==p); // never seek string contact
    testEncoderOnline=false; advance(10); testEncoderOnline=true; advance(10);
    assert(!guitar::encValid); advance(1000); assert(pulses::snapshot().press==p);
    command("PRESS 0"); untilIdle(); command("NEUTRAL"); untilIdle(); assert(guitar::encValid);
    skipPress=true; encoderBias-=10; advance(5000); assert(!guitar::correctionArmed && !guitar::busy());
    assert(Preferences::writes==writes);
  } else if (test == "queue_limits") {
    ready();
    for(int i=0;i<100;++i) command("GOTO 100");
    assert(guitar::qCount<=guitar::QUEUE_CAP);
    assert(Serial.output.find("queue full")!=std::string::npos);
    command("STOP"); assert(!guitar::busy());
    command("GOTO 100"); expectError("SET pressSpeed 500"); expectError("SAVEFRET 2"); expectError("FPRESS 2 90");
    command("STOP"); expectError("GOTO -1"); expectError("GOTO 331");
    expectError("FRET 12 80"); assert(!guitar::busy()); // invalid combined operation must not press
    command("EN 0 0"); assert(!guitar::homed && !guitar::neutral); expectError("GOTO 10");
  } else if (test == "endstop_directions") {
    ready(); command("GOTO 100"); untilIdle();
    switchMode=2; command("GOTO 0"); advance(10);
    assert(!guitar::homed && !guitar::neutral && !guitar::busy());
    assert(Serial.output.find("unexpected home switch")!=std::string::npos);
    auto stopped=pulses::snapshot(); advance(1000); assert(pulses::snapshot().slide==stopped.slide);
    switchMode=0; command("SET pressRev 0"); int32_t before=physicalPress;
    command("WIND 1"); untilIdle(); assert(physicalPress<before);
    command("SET pressRev 1"); before=physicalPress;
    command("WIND 1"); untilIdle(); assert(physicalPress>before);
    command("SET slideRev 1"); assert(!guitar::homed && !guitar::neutral);
    assert(Preferences::storage["guitar"]["slideRev"]==1);
  } else if (test == "servo_fast") {
    ready(); command("SET pickSpeed 1");
    uint32_t oldDuty=testLedcDuty;
    command("PLUCK FAST");
    assert(guitar::pick.current()==100 && guitar::pick.target()==100 && guitar::pick.isRunning());
    assert(testLedcDuty>oldDuty); expectError("PLUCK FAST");
    command("STOP"); assert(!guitar::motorOn[2] && !guitar::pick.enabled() && testLedcDuty==0);
    command("EN 2 1"); command("SET pickFast 0"); command("PLUCK");
    assert(guitar::pick.current()==100 && guitar::pick.target()==80);
    advance(20); assert(guitar::pick.current()<100 && guitar::pick.current()>99);
    command("STOP"); assert(guitar::motorOn[2]);
    command("SET pickFast 1"); command("PLUCK");
    assert(guitar::pick.current()==80 && guitar::pick.target()==80);
    advance(200); assert(!guitar::pick.isRunning());
    assert(guitar::cfg(guitar::PICK_SPEED)==1 && Preferences::storage["guitar"]["pickFast"]==1);
    expectError("PLUCK MEDIUM"); expectError("PLUCK FAST 2");
  } else if (test == "adaptive_spacing") {
    ready();for(int f=1;f<=12;++f){command("SETFRETMM "+std::to_string(f)+" "+std::to_string(300-(f-1)*24));command("FPRESS "+std::to_string(f)+" 237.8");}
    command("PLAY 9 120");std::cerr<<"Requested 120 BPM, player selected "<<guitar::songBpm<<" BPM\n";
    assert(guitar::songBpm==120);assert(guitar::songGapCount>0);
    std::vector<uint32_t> times;std::vector<float> slots;for(int i=0;i<ARRAY_LEN(HAPPY_BIRTHDAY);++i)slots.push_back(guitar::songSlots[i]);
    size_t consumed=0;uint64_t deadline=testUs+uint64_t(300000)*1000;watchLift=watchSongSequence=true;
    while(guitar::songState!=guitar::SG_IDLE){advance(1);assert(testUs<deadline);size_t pos=Serial.output.find("N ",consumed);if(pos!=std::string::npos){times.push_back(millis());consumed=Serial.output.find('\n',pos)+1;}}
    watchLift=watchSongSequence=false;
    assert(times.size()==ARRAY_LEN(HAPPY_BIRTHDAY));
    int worst=0;for(size_t i=1;i<times.size();++i)worst=std::max(worst,std::abs(int(times[i]-times[i-1])-int(slots[i-1])));
    assert(worst<=5);assert(std::abs(int(times[1]-times[0])-375)<=5);
    std::cerr<<"Adaptive Birthday: requested="<<guitar::songBpm<<", added gaps="<<guitar::songGapCount<<", worst planned-interval error="<<worst<<" ms\n";
  } else if (test == "note_articulation") {
    ready();for(int f=1;f<=12;++f){command("SETFRETMM "+std::to_string(f)+" "+std::to_string(f*3));command("FPRESS "+std::to_string(f)+" 12");}
    const Note notes[]={{1,1,.5f,.25f},{1,.5f,1},{2,1,1},{0,.5f},{0,.5f},{3,1,1}};
    const SongInfo info{"Articulation fixture",notes,ARRAY_LEN(notes)};
    command("SET songGatePct 80");
    assert(std::fabs(guitar::gateOf(notes[3])-.8f)<.001f);
    assert(guitar::cycleFor(notes[0],1));assert(!guitar::cycleFor(notes[1],1));
    // Use the production start path, then substitute a score with optional note metadata.
    guitar::cmdPlay(1,"60");assert(guitar::songState==guitar::SG_WAIT);
    guitar::song=notes;guitar::songLen=ARRAY_LEN(notes);assert(guitar::prepareSchedule(info,60));
    assert(guitar::songNominalSlots[0]==1250&&guitar::songSlots[0]==1250);
    unsigned writes=Preferences::writes;watchLift=watchSongSequence=true;
    uint64_t deadline=testUs+uint64_t(30000)*1000;while(guitar::songState!=guitar::SG_IDLE){advance(1);assert(testUs<deadline);}
    watchLift=watchSongSequence=false;
    size_t n=Serial.output.find("N 0|");int idx,fret;float late,due,actual,peak,slot,score,hold;
    assert(std::sscanf(Serial.output.c_str()+n,"N %d|%d|%f|%f|%f|%f|%f|%f|%f",&idx,&fret,&late,&due,&actual,&peak,&slot,&score,&hold)==9);
    assert(slot==1250&&score==1250&&hold==500);
    size_t r=Serial.output.find("T 1|release|");unsigned released=0;assert(r!=std::string::npos);
    assert(std::sscanf(Serial.output.c_str()+r,"T 1|release|%u",&released)==1);
    assert(std::fabs(released-actual-500)<=2);
    assert(Serial.output.find("T 1|wait to press|")!=std::string::npos);
    assert(Serial.output.find("N 5|3|")!=std::string::npos&&Serial.output.find("DFAULT")==std::string::npos);
    assert(Preferences::writes==writes);
  } else if (test == "fractional_beats") {
    ready();for(int f=1;f<=12;++f)command("SETFRETMM "+std::to_string(f)+" "+std::to_string(f*3));
    command("SET songSpacing 0");Note notes[64];for(auto& note:notes)note={0,.5f};
    const SongInfo info{"Fractional beats fixture",notes,64};
    guitar::cmdPlay(1,"113");assert(guitar::songState==guitar::SG_WAIT);
    guitar::song=notes;guitar::songLen=64;assert(guitar::prepareSchedule(info,113));assert(guitar::songBpm==113);
    std::vector<uint32_t> times;size_t consumed=0;uint64_t deadline=testUs+uint64_t(30000)*1000;
    while(guitar::songState!=guitar::SG_IDLE){advance(1);assert(testUs<deadline);size_t pos=Serial.output.find("N ",consumed);if(pos!=std::string::npos){times.push_back(millis());consumed=Serial.output.find('\n',pos)+1;}}
    assert(times.size()==64);for(size_t i=1;i<times.size();++i)assert(std::abs(int(times[i]-times[0])-int(std::llround(i*.5*60000/113)))<=2);
    assert(guitar::songGapCount==0);
  } else if (test == "rhythm_regression") {
    ready();
    command("SET songSpacing 0");
    for(int f=1;f<=12;++f){command("SETFRETMM "+std::to_string(f)+" "+std::to_string(300-(f-1)*24));command("FPRESS "+std::to_string(f)+" 237.8");}
    command("PLAY 1 240");
    std::vector<uint32_t> times;size_t consumed=0;uint64_t deadline=testUs+uint64_t(600000)*1000;
    while(guitar::songState!=guitar::SG_IDLE){
      advance(1);assert(testUs<deadline);size_t pos=Serial.output.find("N ",consumed);
      if(pos!=std::string::npos){times.push_back(millis());consumed=Serial.output.find('\n',pos)+1;}
    }
    int worst=0;
    for(size_t i=1;i<times.size();++i){int expected=int(TWINKLE[i-1].beats*60000/guitar::songBpm);worst=std::max(worst,std::abs(int(times[i]-times[i-1])-expected));}
    std::cerr<<"Rhythm: effective BPM="<<guitar::songBpm<<", worst interval error="<<worst<<" ms\n";
    assert(worst<=5);
    assert(times.size()==ARRAY_LEN(TWINKLE));
  } else if (test == "birthday_rhythm") {
    ready();
    command("SET songSpacing 0");
    for(int f=1;f<=12;++f){command("SETFRETMM "+std::to_string(f)+" "+std::to_string(300-(f-1)*24));command("FPRESS "+std::to_string(f)+" 237.8");}
    command("PLAY 9 120");assert(guitar::songBpm<=120);
    std::vector<uint32_t> times;size_t consumed=0;uint64_t deadline=testUs+uint64_t(600000)*1000;
    watchLift=watchSongSequence=true;
    while(guitar::songState!=guitar::SG_IDLE){advance(1);assert(testUs<deadline);size_t pos=Serial.output.find("N ",consumed);if(pos!=std::string::npos){times.push_back(millis());consumed=Serial.output.find('\n',pos)+1;}}
    watchLift=watchSongSequence=false;int worst=0;
    for(size_t i=1;i<times.size();++i){int expected=int(lround(HAPPY_BIRTHDAY[i-1].beats*60000/guitar::songBpm));worst=std::max(worst,std::abs(int(times[i]-times[i-1])-expected));}
    std::cerr<<"Happy Birthday: effective BPM="<<guitar::songBpm<<", notes="<<times.size()<<", worst interval error="<<worst<<" ms\n";
    assert(times.size()==ARRAY_LEN(HAPPY_BIRTHDAY)&&worst<=5);
  } else if(test=="encoder_transient_lag"||test=="encoder_persistent_lag"||test=="encoder_settled_lag"||test=="encoder_emergency_lag"){
    ready();for(int f=1;f<=12;++f){command("SETFRETMM "+std::to_string(f)+" "+std::to_string(f*3));command("FPRESS "+std::to_string(f)+" 237.8");}
    assert(guitar::cfg(guitar::ENC_MOVE_DEG)==60&&guitar::cfg(guitar::ENC_MOVE_MS)==100);
    expectError("SET encMoveDeg 91");expectError("SET encMoveMs 19");expectError("SET encMoveMs 20.5");
    command("PLAY 3 60");uint64_t deadline=testUs+uint64_t(10000)*1000;
    while(!(guitar::songState==guitar::SG_PRESS&&guitar::busy())){advance(1);assert(testUs<deadline);}
    advance(20);encoderBias=test=="encoder_persistent_lag"?-70:test=="encoder_emergency_lag"?-95:-57.1f;
    if(test=="encoder_transient_lag"){
      advance(40);assert(guitar::songState!=guitar::SG_IDLE&&guitar::neutral);
      encoderBias=0;advance(40);assert(guitar::songState!=guitar::SG_IDLE&&guitar::neutral);
      assert(Serial.output.find("E 0|")!=std::string::npos);
      deadline=testUs+uint64_t(120000)*1000;while(guitar::songState!=guitar::SG_IDLE){advance(1);assert(testUs<deadline);}
      assert(Serial.output.find("DONE ")!=std::string::npos&&Serial.output.find("DFAULT")==std::string::npos);
    }else{
      if(test=="encoder_persistent_lag"){advance(90);assert(guitar::songState!=guitar::SG_IDLE);advance(30);}
      else if(test=="encoder_emergency_lag")advance(28);
      else{deadline=testUs+uint64_t(3000)*1000;while(guitar::songState!=guitar::SG_IDLE){advance(1);assert(testUs<deadline);}}
      assert(guitar::songState==guitar::SG_IDLE&&!guitar::neutral&&!guitar::encValid);
      auto stopped=pulses::snapshot();encoderBias=0;advance(2000);assert(pulses::snapshot().press==stopped.press&&!guitar::neutral);
      assert(Serial.output.find("DFAULT")!=std::string::npos);
      assert(guitar::encoderFaultValid&&std::fabs(guitar::encoderFaultError)>50&&Serial.output.find("DFENC ")!=std::string::npos);
    }
  } else if (test == "encoder_song_regression") {
    ready();for(int f=1;f<=12;++f)command("SETFRETMM "+std::to_string(f)+" "+std::to_string(f*3));
    command("SET encMoveDeg 20");command("SET encMoveMs 20"); // Explicit legacy sensitivity remains available.
    command("PLAY 1 120");advance(1000);encoderBias=-25;advance(100);
    assert(Serial.output.find("ALERT encoder 20")!=std::string::npos);
    encoderBias=-35;advance(100);
    assert(guitar::songState==guitar::SG_IDLE && !guitar::busy());
  } else if(test=="rhythm_limits"){
    ready();assert(Serial.txBufferSize>=2048);
    guitar::Move a{0,0,guitar::ABSOLUTE},b{2000,-2000,guitar::ABSOLUTE};
    float normal=guitar::moveTime(a,b),fast=guitar::moveTime(a,b,false,2);
    assert(std::fabs(fast/normal-.5f)<.001f);
    for(int f=1;f<=12;++f)command("SETFRETMM "+std::to_string(f)+" "+std::to_string(f*3));
    auto before=pulses::snapshot();unsigned writes=Preferences::writes;
    command("PLAN 9 120");command("SYNC");
    assert(Serial.output.find("R 9|120.00|")!=std::string::npos&&Serial.output.find("K ")!=std::string::npos);
    assert(!guitar::busy()&&pulses::snapshot().slide==before.slide&&Preferences::writes==writes);
    command("PLAY 9 120");
    while(!(guitar::songState==guitar::SG_READY&&guitar::beatStarted))advance(1);
    testUs+=500000;guitarLoop();
    assert(guitar::songState==guitar::SG_IDLE&&Serial.output.find("beat deadline missed")!=std::string::npos);
  } else if(test=="encoder_hard_stop"){
    ready();command("PRESSTO 100");advance(20);encoderBias=-35;advance(8);
    assert(Serial.output.find("ALERT encoder 30")!=std::string::npos&&guitar::busy());
    advance(72);
    assert(!guitar::busy()&&!guitar::neutral&&!guitar::encValid);
    assert(Serial.output.find("ALERT encoder 10")!=std::string::npos&&Serial.output.find("ALERT encoder 20")!=std::string::npos&&Serial.output.find("ALERT encoder 30")!=std::string::npos);
    auto stopped=pulses::snapshot();advance(1000);assert(pulses::snapshot().press==stopped.press);
  } else if (test == "playback") {
    ready();
    for(int f=1;f<=12;++f) { command("SETFRETMM "+std::to_string(f)+" "+std::to_string(f*3)); command("FPRESS "+std::to_string(f)+" "+std::to_string(10+f*2)); }
    for(int n=1;n<=SONG_COUNT;++n) {
      Serial.output.clear(); command("PLAY "+std::to_string(n)+" 240");
      size_t consumed=0; int note=0;
      uint64_t deadline=testUs+uint64_t(180000)*1000;
      while(guitar::songState!=guitar::SG_IDLE) {
        advance(1); assert(testUs<deadline);
        size_t pos=Serial.output.find("N ",consumed);
        if(pos!=std::string::npos) {
          int idx,fret,late; assert(std::sscanf(Serial.output.c_str()+pos,"N %d|%d|%d",&idx,&fret,&late)==3);
          assert(idx==note && fret==SONGS[n-1].notes[note].fret);
          float depth=fret ? guitar::pressAt(fret) : 0;
          assert(std::fabs(guitar::offsetDeg()-depth)<0.3f);
          consumed=Serial.output.find('\n',pos)+1; ++note;
        }
      }
      assert(note==SONGS[n-1].len && std::fabs(guitar::offsetDeg())<0.3f);
    }
    command("PLAY 1 240"); advance(500); command("STOP"); auto s=pulses::snapshot(); advance(1000);
    assert(guitar::songState==guitar::SG_IDLE && pulses::snapshot().slide==s.slide && pulses::snapshot().press==s.press);
  } else { assert(false); }
  std::cout << "PASS " << test << '\n';
}
