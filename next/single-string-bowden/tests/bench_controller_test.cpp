#include "Arduino.h"
#include "FastAccelStepper.h"
#include "Wire.h"
#include "Preferences.h"
#include "../firmware/guitar_robot2/controller.cpp"
#include "../firmware/guitar_robot2/pulse_engine.cpp"
#include <cassert>
#include <iostream>
TestSerial Serial;TwoWire Wire(0);uint64_t testUs=0;void(*testTimer)()=nullptr;
bool testEncoderOnline=true;int pins[40]={};
uint64_t pressEmitted=0;
double shaftDeg[2]={100,100},shaftSign[2]={1,1};double carriageMm=50;bool frozen[2]={false,false};
uint32_t millis(){return testUs/1000;}uint32_t micros(){return uint32_t(testUs);}
void pinMode(int,int){}void digitalWrite(int p,int v){pins[p]=v;}
int digitalRead(int p){return p==13?(carriageMm<=0?LOW:HIGH):pins[p];}
void advanceUs(uint32_t us){
 while(us){uint32_t dt=std::min(us,uint32_t(100));testUs+=dt;us-=dt;
  for(size_t i=0;i<FastAccelStepper::all.size();++i){
   auto* a=FastAccelStepper::all[i];int before=a->rawCounter;a->elapseUs(dt);int emitted=a->rawCounter-before;if(i==1)pressEmitted+=std::abs(emitted);
   if(i<2&&!frozen[i]&&pins[i==0?14:23]==LOW){shaftDeg[i]+=shaftSign[i]*emitted*360.0/1600;if(i==0)carriageMm-=emitted*guitar::cfg(guitar::MM_REV)/1600;}
  }
 }
}
void delayMicroseconds(uint32_t us){advanceUs(us);}void delay(uint32_t ms){advanceUs(ms*1000);}
float testEncoderAngle(){return float(shaftDeg[1]);}float busAngle(int bus){return float(shaftDeg[bus==1?0:1]);}
void command(const std::string& text,bool authenticate=true){
 std::string word=text.substr(0,text.find(' '));
 bool read=word=="BENCH"||word=="BENCHARM"||word=="BENCHTRACE"||word=="STOP"||word=="STATE"||word=="CFG"||word=="FRETS"||word=="SONGS"||word=="PING"||word=="SYNC";
 std::string line=authenticate&&guitar::benchArmed&&!read?std::string("BENCHDO ")+guitar::benchBootId+" "+text:text;
 for(char c:line+"\n")Serial.input.push_back(c);guitarLoop();
}
void step(){advanceUs(1000);guitarLoop();}
void drain(){for(int k=0;k<100&&benchSerial.pending();++k)step();}
void idle(){for(int k=0;k<240000;++k){if(k%500==0)command("BENCH");step();if(guitar::exclusiveIdle()&&!guitar::benchSlidePending&&!guitar::pick.isRunning()){drain();return;}}std::cerr<<Serial.output;assert(!"idle timeout");}
void sourceCalibration(){
 Preferences::storage["guitar"]={{"mmPerRev",80},{"spoolMm",15.8},{"slidePPR",1600},{"pressPPR",1600}};
 for(int n=1;n<=12;++n){Preferences::storage["fretmm"][std::to_string(n)]=20+n*15;Preferences::storage["fdepth"][std::to_string(n)]=90;}
}
int main(){
 std::cout.setf(std::ios::unitbuf);
 sourceCalibration();auto original=Preferences::storage;
 assert(guitar::benchImportSettings());guitar::loadSettings();auto originBaseline=Preferences::storage;
 for(int cutoff=0;cutoff<35;++cutoff){
  Preferences::storage=originBaseline;guitar::params[guitar::HOME_BACKOFF].val=3;guitar::loadSettings();
  Preferences::failAfter=cutoff;guitar::migrateBackoffToSix();Preferences::failAfter=-1;
  guitar::loadSettings();assert(guitar::migrateBackoffToSix());guitar::loadSettings();
  assert(guitar::cfg(guitar::HOME_BACKOFF)==6);
  for(int f=1;f<=12;++f)assert(std::abs(guitar::fretMm[f]-(20+f*15-3))<.01);
  auto writes=Preferences::writes;assert(guitar::migrateBackoffToSix());assert(writes==Preferences::writes);
 }
 Preferences::storage=originBaseline;guitar::params[guitar::HOME_BACKOFF].val=3;Preferences::failAfter=-1;
 std::cout<<"PASS 6 mm origin migration: all interrupted write positions recover, no double shift\n";
 guitar::params[guitar::MM_REV].val=40;
 testWireAngle=busAngle;testWireAdvance=advanceUs;
 guitarSetup();for(int k=0;k<30;++k)step();drain();
 std::cout<<"20T idle tracker: "<<benchenc::faultName(guitar::benchSlide.state().fault)<<"\n";
 assert(guitar::benchHealthy());
 assert(guitar::engineOk&&guitar::benchStorageOk);
 assert(guitar::cfg(guitar::FOLLOW)==0&&guitar::cfg(guitar::PRESS_DEG)==0);
 for(int f=1;f<=12;++f)assert(std::isnan(guitar::fretPress[f]));
 for(float mm:{0.f,50.f,150.f,300.f}){guitar::fretTrim[1]=180;assert(guitar::ropeSteps(mm,0)==0);assert(guitar::ropeSteps(mm,90)==400);}
 guitar::params[guitar::FOLLOW].val=100;assert(guitar::ropeSteps(200,0)==0);guitar::params[guitar::FOLLOW].val=0;
 // Explicit fresh calibration for the simulated Bowden mechanism, never imported.
 guitar::params[guitar::PRESS_DEG].val=90;
 std::cout<<"PASS Bowden position-independent spool, no old press import, geometry invariant\n";
 assert(!guitar::benchArmed&&!guitar::motorOn[0]&&!guitar::motorOn[1]&&!guitar::motorOn[2]);
 assert(pins[14]==HIGH&&pins[23]==HIGH);
 auto rawBefore=pulses::snapshot();auto pulsesBefore=pressEmitted;
 for(const char* axis:{"SLIDE","PRESS"}){
  Serial.output.clear();command(std::string("READENC ")+axis,false);drain();
  assert(Serial.output.find("E {")!=std::string::npos&&Serial.output.find("\"transportOk\":true")!=std::string::npos);
  assert(!guitar::benchArmed&&!guitar::homed&&!guitar::neutral&&pins[14]==HIGH&&pins[23]==HIGH);
 }
 auto rawAfter=pulses::snapshot();assert(rawAfter.slide==rawBefore.slide&&rawAfter.press==rawBefore.press&&pressEmitted==pulsesBefore);
 testWireOnline[1]=false;Serial.output.clear();command("READENC SLIDE",false);drain();
 assert(Serial.output.find("\"transportOk\":false")!=std::string::npos&&Serial.output.find("\"rawDeg\":null")!=std::string::npos);
 testWireOnline[1]=true;for(int k=0;k<30;++k)step();assert(guitar::benchHealthy());
 testWireFailNext[0]=1;auto recovered=guitar::benchPressBus.read();assert(recovered.transportOk&&recovered.attempts==2);
 testWireFailNext[0]=2;auto persistent=guitar::benchPressBus.read();assert(!persistent.transportOk&&persistent.attempts==2);
 testWireStatus[0]=0x30;auto weak=guitar::benchPressBus.read();assert(weak.transportOk&&!weak.magnetOk()&&weak.attempts==1);testWireStatus[0]=0x20;
 assert(guitar::benchConfig(true).maximumVelocityDegS==11250);
 benchenc::Tracker guard(guitar::benchConfig(true));
 auto sample=[](uint16_t raw,uint64_t us){benchenc::RawReading r;r.raw=raw;r.status=0x20;r.transportOk=true;r.beginUs=us;r.endUs=us+100;return r;};
 assert(guard.update(sample(100,1000),1100));assert(guard.update(sample(100,5000),5100));
 // One half-turn reading between good ones is a read glitch; two in a row is a real fault.
 assert(guard.update(sample(2148,9000),9100)&&guard.healthy(9100)&&guard.state().ignoredReadings==1);
 assert(!guard.update(sample(2148,13000),13100)&&guard.state().fault==benchenc::Fault::HalfTurnAmbiguous);
 guard.configure(guitar::benchConfig(true));assert(guard.update(sample(100,1000),1100));
 assert(!guard.update(sample(100,20000),20100)&&guard.state().fault==benchenc::Fault::SampleGap);
 benchenc::Tracker press(guitar::benchConfig(false));
 assert(press.update(sample(100,1000),1100));double before=press.state().totalRawDeg;
 assert(press.update(sample(600,5000),5100)&&press.state().totalRawDeg==before&&press.state().ignoredReadings==1);
 assert(press.update(sample(101,9000),9100)&&press.healthy(9100)&&std::abs(press.state().totalRawDeg-before-benchenc::kCountDeg)<1e-9);
 assert(press.update(sample(600,13000),13100));
 assert(!press.update(sample(600,17000),17100)&&press.state().fault==benchenc::Fault::ImplausibleIncrement&&std::abs(press.state().lastJumpDeg-499*benchenc::kCountDeg)<1e-6);
 press.configure(guitar::benchConfig(false));assert(press.update(sample(100,1000),1100));
 assert(press.update(sample(101,31000),31100,true)&&press.healthy(31100)); // 30 ms stall, shaft held still
 auto ignoredBefore=press.state().ignoredReadings;
 assert(press.update(sample(214,61000),61100,true)&&press.state().ignoredReadings==ignoredBefore+1); // 10 deg after a stall: suspect
 assert(!press.update(sample(214,65000),65100,true)&&press.state().fault==benchenc::Fault::ImplausibleIncrement);
 press.configure(guitar::benchConfig(false));assert(press.update(sample(100,1000),1100));
 assert(!press.update(sample(100,31000),31100,false)&&press.state().fault==benchenc::Fault::SampleGap);
 std::cout<<"PASS stopped raw reads without arm/Home/Neutral, no pulses or enable; offline null; true half-turn/gap guards retained\n";
 Serial.output.clear();
 testWireOnline[0]=testWireOnline[1]=false;for(int k=0;k<30;++k)step();
 guitar::benchFault=true;guitar::benchFaultReason="test stepper fault";
 command(std::string("BENCHARM ")+guitar::benchBootId);assert(guitar::benchArmed);
 auto independentBefore=pulses::snapshot();auto emittedBefore=pressEmitted;
 for(const char* c:{"EN 2 1","JOG 2 1","PICKPOS 1","PLUCK","PICKPOS 2","SET pickPos1 80","SET pickPos2 100"}){
  Serial.output.clear();command(c);idle();assert(Serial.output.find("ERR ")==std::string::npos);
 }
 auto independentAfter=pulses::snapshot();assert(independentAfter.slide==independentBefore.slide&&independentAfter.press==independentBefore.press&&pressEmitted==emittedBefore);
 assert(guitar::benchFault&&!guitar::homed&&!guitar::neutral&&!guitar::motorOn[0]&&!guitar::motorOn[1]);
 command("EN 2 0");guitar::benchArmed=false;guitar::benchFault=false;guitar::benchFaultReason="none";
 testWireOnline[0]=testWireOnline[1]=true;for(int k=0;k<30;++k)step();
 std::cout<<"PASS independent manual pick with both encoders disconnected, no Home/Neutral and latched stepper fault\n";
 command("BENCH");drain();assert(Serial.output.find("single-string-bowden")!=std::string::npos);
 command("ENALL 1");assert(!guitar::motorOn[0]);command("BENCHARM wrong");assert(!guitar::benchArmed);
 command(std::string("BENCHARM ")+guitar::benchBootId);assert(guitar::benchArmed);
 command("ENALL 1");assert(guitar::motorOn[0]&&guitar::motorOn[1]&&guitar::motorOn[2]);
 command("HOME",false);assert(guitar::homeState==guitar::H_IDLE);
 std::cout<<"PASS disabled boot, identity and current-token arm\n";
 command("HOME");idle();
 if(!guitar::homed||!guitar::benchSlide.referenceValid()){std::cerr<<Serial.output;return 2;}
 assert(guitar::benchSlideDirection==-1&&std::abs(guitar::benchSlideMeasuredMm())<.25);
 command("NEUTRAL");testWireFailNext[0]=1;idle();if(!guitar::neutral||!guitar::encValid){std::cerr<<Serial.output;return 3;}
 assert(std::abs(carriageMm-guitar::cfg(guitar::HOME_BACKOFF))<=.1);
 for(int repeat=0;repeat<3;++repeat){command("HOME");idle();assert(guitar::homed&&std::abs(carriageMm-guitar::cfg(guitar::HOME_BACKOFF))<=.1);}
 command("NEUTRAL");idle();
 guitar::neutral=guitar::encValid=false;command("HOME");idle();auto beforeNeutral=pressEmitted;
 command("NEUTRAL");idle();assert(guitar::neutral&&guitar::encValid&&pressEmitted==beforeNeutral);
 auto idlePulses=pressEmitted;shaftDeg[1]+=1.5;for(int k=0;k<500;++k)step();assert(pressEmitted==idlePulses);
 shaftDeg[1]-=1.5;for(int k=0;k<30;++k)step();
 std::cout<<"PASS idle press correction ignores 1.5-degree encoder variation\n";
 advanceUs(40000);for(int k=0;k<30;++k)step(); // loop blocked 40 ms (flash save) while idle
 assert(guitar::homed&&guitar::neutral&&guitar::encValid&&guitar::benchSlide.referenceValid()&&!guitar::benchFault);
 std::cout<<"PASS a 40 ms idle stall (settings save) keeps Home, Neutral and both encoder references\n";
 Serial.output.clear();command("HOME");for(int k=0;k<40;++k)step();
 assert(guitar::homeState!=guitar::H_IDLE);testWireGlitchNext[0]=1;testWireGlitchNext[1]=1;idle();
 if(!guitar::homed||guitar::benchFault){std::cerr<<Serial.output;return 7;}
 drain();assert(Serial.output.find("WARN press encoder: ignored 1 single bad reading")!=std::string::npos);
 assert(Serial.output.find("WARN slide encoder: ignored 1 single bad reading")!=std::string::npos);
 std::cout<<"PASS one corrupted press and slide reading during Home is ignored and reported; Home completes\n";
 command("NEUTRAL");idle();assert(guitar::neutral);
 Serial.output.clear();command("HOME");for(int k=0;k<40;++k)step();testWireGlitchNext[0]=2;idle();drain();
 if(!guitar::benchFault||guitar::homed||Serial.output.find("jumped 45.0 deg")==std::string::npos){std::cerr<<Serial.output;return 8;}
 std::cout<<"PASS two bad press readings in a row still stop Home with the jump size in the message\n";
 for(int k=0;k<30;++k)step();command("HOME");idle();command("NEUTRAL");idle();assert(guitar::homed&&guitar::neutral&&!guitar::benchFault);
 std::cout<<"PASS restored S-curve Home, 6 mm backoff; known-direction Neutral emits no steps\n";
 for(const char* wind:{"WIND 200","WIND -200"}){command(wind);idle();assert(guitar::homed&&guitar::neutral&&!guitar::benchFault&&std::abs(guitar::encError())<1);}
 std::cout<<"PASS 200 mm wind and unwind retain Home and Neutral in simulation\n";
 {auto pressBefore=pressEmitted;Serial.output.clear();
  command("HOME");for(int k=0;k<40;++k)step();assert(guitar::homeState!=guitar::H_IDLE);
  command("STOP");for(int k=0;k<30;++k)step();
  assert(!guitar::homed&&guitar::neutral&&guitar::encValid);
  command("HOME");idle();
  if(!guitar::homed||!guitar::neutral||!guitar::encValid||guitar::benchFault){std::cerr<<Serial.output;return 9;}
  assert(pressEmitted==pressBefore&&Serial.output.find("neutral retained")!=std::string::npos);
  float savedMm[2]={guitar::fretMm[3],guitar::fretMm[7]},savedTrim[2]={guitar::fretTrim[3],guitar::fretTrim[7]};
  guitar::fretMm[3]=60;guitar::fretTrim[3]=5;guitar::fretMm[7]=120;guitar::fretTrim[7]=-4;
  guitar::Move mv[guitar::BATCH_CAP];assert(guitar::planGoto(guitar::planned(),150,mv)==2&&mv[1].press==mv[0].press);
  guitar::fretMm[3]=savedMm[0];guitar::fretMm[7]=savedMm[1];guitar::fretTrim[3]=savedTrim[0];guitar::fretTrim[7]=savedTrim[1];
  std::cout<<"PASS Bowden: STOP during Home and re-Home keep Neutral with no press steps; old trims never split travel\n";}
 for(const char* c:{"FRET 1 0","FRET 5 0","FRET 12 0","PRESS 1","PRESS 0","PLUCK FAST"}){
  auto pressBefore=pressEmitted;Serial.output.clear();command(c);idle();
  if(std::string(c).rfind("FRET ",0)==0)assert(pressEmitted==pressBefore);
  if(guitar::benchFault||Serial.output.find("ERR ")!=std::string::npos){std::cerr<<c<<"\n"<<Serial.output;return 4;}
  assert(guitar::homed&&guitar::neutral);
 }
 for(const auto& entry:original)assert(Preferences::storage[entry.first]==entry.second);
 std::cout<<"PASS coordinated frets, press/release, pick and production calibration preservation\n";
 {// Bowden press: + always winds; after Neutral Wind moves only the finger.
  Serial.output.clear();command("WIND 2");idle();for(int k=0;k<60;++k)step();drain();
  double expect=lround(2*guitar::degPerRopeMm()*guitar::pressStepsPerDeg())/guitar::pressStepsPerDeg();
  if(!guitar::neutral||std::abs(guitar::offsetDeg()-expect)>.01||Serial.output.find("INFO Wind +2.00 mm: commanded +14.4 deg, shaft +14.")==std::string::npos){std::cerr<<Serial.output;return 10;}
  // No auto-correction: a slow 5-degree shaft drift at rest moves nothing.
  auto idle0=pressEmitted;for(int k=0;k<10;++k){shaftDeg[1]+=.5;for(int j=0;j<10;++j)step();}
  for(int k=0;k<500;++k)step();assert(pressEmitted==idle0&&guitar::neutral);
  for(int k=0;k<10;++k){shaftDeg[1]-=.5;for(int j=0;j<10;++j)step();}
  // Go lifts the finger to Neutral first; the press motor is still while sliding.
  auto lift0=pressEmitted;command("GOTO 30");idle();for(int k=0;k<60;++k)step();
  assert(std::abs(guitar::offsetDeg())<.01&&pressEmitted-lift0==uint64_t(lround(expect*guitar::pressStepsPerDeg()))&&guitar::neutral);
  std::cout<<"PASS Wind after Neutral moves only the finger and is logged; no idle auto-correction; Go lifts then slides\n";
  // Press DIR not reaching the driver (simulated reversed shaft): stop, keep Home.
  shaftSign[1]=-1;Serial.output.clear();command("WIND 1");idle();for(int k=0;k<60;++k)step();drain();shaftSign[1]=1;
  if(Serial.output.find("ERR press motor turned the wrong way")==std::string::npos||guitar::neutral||!guitar::homed||guitar::benchFault||guitar::encSign){std::cerr<<Serial.output;return 11;}
  command("NEUTRAL");idle();for(int k=0;k<60;++k)step();assert(guitar::neutral&&guitar::encSign);
  frozen[1]=true;Serial.output.clear();command("WIND 1");idle();for(int k=0;k<60;++k)step();drain();frozen[1]=false;
  if(Serial.output.find("ERR press motor did not turn")==std::string::npos||guitar::neutral||!guitar::homed){std::cerr<<Serial.output;return 12;}
  command("NEUTRAL");idle();for(int k=0;k<60;++k)step();assert(guitar::neutral&&guitar::homed&&!guitar::benchFault);
  std::cout<<"PASS press turning the wrong way or not at all stops with a DIR/wiring message; Home kept\n";}
 auto beforeRejected=pulses::snapshot();
 command("BENCHDO wrong GOTO 25",false);command("GOTO 25",false);drain();
 auto afterRejected=pulses::snapshot();
 assert(!guitar::busy()&&afterRejected.slide==beforeRejected.slide&&afterRejected.press==beforeRejected.press);
 assert(guitar::benchArmed);
 std::cout<<"PASS wrong-envelope token and raw motion rejected even during an armed session\n";
 assert(std::string(SONGS[0].name).find("Twinkle")!=std::string::npos);
 assert(std::string(SONGS[8].name).find("Happy Birthday")!=std::string::npos);
 for(const char* song:{"PLAY 1 120","PLAY 9 120"}){
  Serial.output.clear();command(song);idle();
  if(guitar::benchFault||Serial.output.find("ERR ")!=std::string::npos){std::cerr<<song<<"\n"<<Serial.output;return 5;}
  assert(Serial.output.find("DONE ")!=std::string::npos&&guitar::lateMax<=25);
  std::cout<<"PASS "<<song<<" completes on its adaptive schedule; board lateness <=25ms\n";
 }
 assert(guitar::cfg(guitar::SONG_SPACING)==1); // Added preparation gaps are intentional; this is not strict 120 BPM.
 for(int k=0;k<4500;++k)step(); // No heartbeat while genuinely idle.
 assert(!guitar::benchArmed&&!guitar::benchFault);
 beforeRejected=pulses::snapshot();
 command(std::string("BENCHDO ")+guitar::benchBootId+" GOTO 25",false);command("GOTO 25",false);drain();
 afterRejected=pulses::snapshot();assert(!guitar::busy()&&beforeRejected.slide==afterRejected.slide);
 command(std::string("BENCHARM ")+guitar::benchBootId);assert(guitar::benchArmed);
 std::cout<<"PASS idle lease expiry rejects stale page commands until a fresh arm handshake\n";
 command("FRET 1 0");for(int k=0;k<20;++k)step();command("STOP");idle();assert(!pulses::snapshot().running);
 std::cout<<"PASS operator STOP\n";
 command("HOME");idle();command("NEUTRAL");idle();
 frozen[0]=true;command("FRET 12 0");idle();assert(guitar::benchFault&&!guitar::homed&&!guitar::neutral);frozen[0]=false;
 std::cout<<"PASS shaft non-movement faults despite emitted steps\n";
 for(int k=0;k<30;++k)step();assert(guitar::benchHealthy());
 Serial.output.clear();command("HOME");idle();command("NEUTRAL");idle();
 if(!guitar::homed||!guitar::neutral){std::cerr<<Serial.output;return 6;}
 command("FRET 1 0");for(int k=0;k<10;++k)step();testWireOnline[1]=false;for(int k=0;k<5;++k)step();
 assert(guitar::benchFault&&!guitar::homed&&!guitar::neutral);testWireOnline[1]=true;
 std::cout<<"PASS sensor disconnection stops and invalidates references\n";
 for(int k=0;k<30;++k)step();assert(guitar::benchHealthy());
 command("HOME");idle();command("NEUTRAL");idle();command("FRET 1 0");idle();
 command("SET pressSpeed 10");command("PRESS 1");assert(guitar::busy());
 for(int k=0;k<5000&&!guitar::benchFault;++k)step(); // No host heartbeat; feeder and sensors still serviced.
 assert(guitar::benchFault&&!guitar::benchArmed&&!pulses::snapshot().running);
 assert(std::string(guitar::benchFaultReason).find("heartbeat")!=std::string::npos);
 std::cout<<"PASS host heartbeat loss stops long loaded-command sequence while feeder remains serviced\n";
 for(int k=0;k<30;++k)step();assert(guitar::benchHealthy());
 command(std::string("BENCHARM ")+guitar::benchBootId);assert(guitar::benchArmed);
 command("ENALL 1");command("SET pressSpeed 864");
 command("HOME");idle();command("NEUTRAL");idle();
 command("SET pickFast 0");command("SET pickSpeed 1");command("PLUCK");
 assert(guitar::pick.isRunning()&&!guitar::busy()&&guitar::songState==guitar::SG_IDLE);
 for(int k=0;k<5000&&!guitar::benchFault;++k)step();
 assert(!guitar::benchFault&&!guitar::benchArmed&&!guitar::pick.isRunning());
 std::cout<<"PASS connection loss stops manual pick without creating a stepper reference fault\n";
 for(const auto& entry:original)assert(Preferences::storage[entry.first]==entry.second);
 std::cout<<"PASS integrated one-string bench controller\n";
}
