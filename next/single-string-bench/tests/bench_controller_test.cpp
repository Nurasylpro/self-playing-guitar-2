#include "Arduino.h"
#include "FastAccelStepper.h"
#include "Wire.h"
#include "Preferences.h"
#include "../firmware/guitar_robot/controller.cpp"
#include "../firmware/guitar_robot/pulse_engine.cpp"
#include <cassert>
#include <iostream>
TestSerial Serial;TwoWire Wire(0);uint64_t testUs=0;void(*testTimer)()=nullptr;
bool testEncoderOnline=true;int pins[40]={};
double shaftDeg[2]={100,100};double carriageMm=50;bool frozen[2]={false,false};
uint32_t millis(){return testUs/1000;}uint32_t micros(){return uint32_t(testUs);}
void pinMode(int,int){}void digitalWrite(int p,int v){pins[p]=v;}
int digitalRead(int p){return p==13?(carriageMm<=0?LOW:HIGH):pins[p];}
void advanceUs(uint32_t us){
 while(us){uint32_t dt=std::min(us,uint32_t(100));testUs+=dt;us-=dt;
  for(size_t i=0;i<FastAccelStepper::all.size();++i){
   auto* a=FastAccelStepper::all[i];int before=a->rawCounter;a->elapseUs(dt);int emitted=a->rawCounter-before;
   if(i<2&&!frozen[i]&&pins[i==0?14:23]==LOW){shaftDeg[i]+=emitted*360.0/1600;if(i==0)carriageMm-=emitted*80.0/1600;}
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
 testWireAngle=busAngle;testWireAdvance=advanceUs;
 guitarSetup();for(int k=0;k<30;++k)step();drain();
 assert(guitar::engineOk&&guitar::benchStorageOk);
 assert(!guitar::benchArmed&&!guitar::motorOn[0]&&!guitar::motorOn[1]&&!guitar::motorOn[2]);
 assert(pins[14]==HIGH&&pins[23]==HIGH);
 command("BENCH");drain();assert(Serial.output.find("single-string-bench")!=std::string::npos);
 command("ENALL 1");assert(!guitar::motorOn[0]);command("BENCHARM wrong");assert(!guitar::benchArmed);
 command(std::string("BENCHARM ")+guitar::benchBootId);assert(guitar::benchArmed);
 command("ENALL 1");assert(guitar::motorOn[0]&&guitar::motorOn[1]&&guitar::motorOn[2]);
 command("HOME",false);assert(guitar::homeState==guitar::H_IDLE);
 std::cout<<"PASS disabled boot, identity and current-token arm\n";
 command("HOME");idle();
 if(!guitar::homed||!guitar::benchSlide.referenceValid()){std::cerr<<Serial.output;return 2;}
 assert(guitar::benchSlideDirection==-1&&std::abs(guitar::benchSlideMeasuredMm())<.25);
 command("NEUTRAL");idle();if(!guitar::neutral||!guitar::encValid){std::cerr<<Serial.output;return 3;}
 std::cout<<"PASS physical-switch Home, observed slide direction, post-stop reference and neutral\n";
 for(const char* c:{"FRET 1 0","FRET 5 0","FRET 12 0","PRESS 1","PRESS 0","PLUCK FAST"}){
  Serial.output.clear();command(c);idle();
  if(guitar::benchFault||Serial.output.find("ERR ")!=std::string::npos){std::cerr<<c<<"\n"<<Serial.output;return 4;}
  assert(guitar::homed&&guitar::neutral);
 }
 for(const auto& entry:original)assert(Preferences::storage[entry.first]==entry.second);
 std::cout<<"PASS coordinated frets, press/release, pick and production calibration preservation\n";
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
 assert(guitar::benchFault&&!guitar::benchArmed&&!guitar::pick.isRunning());
 assert(std::string(guitar::benchFaultReason).find("heartbeat")!=std::string::npos);
 std::cout<<"PASS servo-only heartbeat loss stops a long software-ramped pick command\n";
 for(const auto& entry:original)assert(Preferences::storage[entry.first]==entry.second);
 std::cout<<"PASS integrated one-string bench controller\n";
}
