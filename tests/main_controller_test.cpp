#include "Arduino.h"
#include "FastAccelStepper.h"
#include "Wire.h"
#include "Preferences.h"
#include "../firmware/guitar_robot/controller.cpp"
#include "../firmware/guitar_robot/pulse_engine.cpp"
#include <cassert>
#include <iostream>
TestSerial Serial;TestWire Wire;uint64_t testUs=0;void(*testTimer)()=nullptr;bool testEncoderOnline=true;int pins[40]={};
uint32_t millis(){return testUs/1000;}uint32_t micros(){return testUs;}
void pinMode(int,int){}void digitalWrite(int p,int v){pins[p]=v;}
int digitalRead(int p){if(p==13&&FastAccelStepper::all.size()>=2)return (1000-FastAccelStepper::all[0]->rawCounter)<=0?LOW:HIGH;return pins[p];}
void delayMicroseconds(uint32_t){}
void delay(uint32_t ms){for(uint32_t k=0;k<ms;k++){testUs+=1000;for(auto* a:FastAccelStepper::all)a->elapseUs(1000);}}
float testEncoderAngle(){return 100+(FastAccelStepper::all.size()<2?0:FastAccelStepper::all[1]->rawCounter*360.0f/1600);}
void command(const char* text){for(char c:std::string(text)+"\n")Serial.input.push_back(c);guitarLoop();}
void untilIdle(){for(int i=0;i<240000;i++){delay(1);guitarLoop();if(guitar::exclusiveIdle())return;}std::cerr<<Serial.output;assert(false);}
int main(int argc,char** argv){
 guitarSetup();assert(guitar::engineOk);
 if(argc>1&&std::string(argv[1])=="motion_bridge"){
  for(int n=1;n<=12;n++){std::string c="SETFRETMM "+std::to_string(n)+" "+std::to_string(320-n*20);command(c.c_str());c="FPRESS "+std::to_string(n)+" 90";command(c.c_str());}
  command("HOME");untilIdle();command("NEUTRAL");untilIdle();
  std::cout<<"READY"<<std::endl;std::string line;
  while(std::getline(std::cin,line)){
   Serial.output.clear();command(line.c_str());std::cout<<Serial.output<<std::flush;Serial.output.clear();
   for(int n=0;n<80;n++){delay(1);guitarLoop();}
   std::cout<<Serial.output<<std::flush;
  }return 0;
 }

 command("SETFRETMM 1 100");command("FPRESS 1 90");
 float depth=guitar::fretPress[1],fret=guitar::fretMm[1],spool=guitar::cfg(guitar::SPOOL);
 command("TESTPROFILE");
 assert(fabsf(guitar::cfg(guitar::SLIDE_SPEED)-1000)<.01f);assert(fabsf(guitar::cfg(guitar::SLIDE_ACCEL)-5712.2f)<.01f);
 assert(fabsf(guitar::cfg(guitar::PRESS_SPEED)-864.0f)<.01f);assert(guitar::cfg(guitar::PRESS_ACCEL)==2000);
 assert(guitar::cfg(guitar::FOLLOW_SPEED)==864.0f&&guitar::cfg(guitar::FOLLOW_ACCEL)==2000);
 assert(guitar::cfg(guitar::SONG_SPEED)==100);assert(guitar::fretPress[1]==depth&&guitar::fretMm[1]==fret&&guitar::cfg(guitar::SPOOL)==spool);

 // Previously saved, untested follow limits must not override measured shaft limits.
 command("SET spoolMm 15.8");command("SET followSpeed 5600");command("SET followAccel 31500");
 guitar::Move origin{0,0,guitar::ABSOLUTE};
 guitar::Move end{int32_t(lroundf(100*guitar::slideStepsPerMm())),guitar::ropeSteps(100,0),guitar::ABSOLUTE};
 float seconds=guitar::moveTime(origin,end);
 float deg=fabsf(end.press/guitar::pressStepsPerDeg());
 float shaftPeak=1.875f*deg/seconds,shaftAccel=5.773503f*deg/(seconds*seconds);
 assert(shaftPeak<=guitar::cfg(guitar::PRESS_SPEED)+.01);
 assert(shaftAccel<=guitar::cfg(guitar::PRESS_ACCEL)+.01);
 auto plan=guitar::cruiseFor(origin,end,1);
 for(int i=0;i<plan.count;i++){
  const auto& q=plan.phases[i];double t=q.ticks*50/1e6;
  double b=double(q.c[1])/motion::ONE,c=double(q.c[2])/motion::ONE,d=double(q.c[3])/motion::ONE;
  for(int j=0;j<=100;j++){double x=j/100.;assert(deg*fabs((b+2*c*x+3*d*x*x)/t)<=guitar::cfg(guitar::PRESS_SPEED)+.1);assert(deg*fabs((2*c+6*d*x)/(t*t))<=guitar::cfg(guitar::PRESS_ACCEL)+.1);}
 }
 Serial.output.clear();command("HOME");untilIdle();assert(guitar::homed);
 command("NEUTRAL");untilIdle();assert(guitar::neutral&&guitar::encValid);
 command("SETFRETMM 5 180");command("SETFRETMM 9 260");
 for(auto c:{"FRET 1 0","FRET 5 0","FRET 9 0","FRET 1 0","PRESS 1","PRESS 0","PRESS 1","PRESS 0"}){
  Serial.output.clear();command(c);untilIdle();
  if(Serial.output.find("ERR ")!=std::string::npos){std::cerr<<c<<" failed\n"<<Serial.output;return 1;}
  assert(guitar::homed&&guitar::neutral);assert(fabsf(guitar::encError())<.5);
 }
 command("FRET 9 0");delay(4);guitarLoop();command("STOP");untilIdle();assert(!pulses::snapshot().running);

 Serial.output.clear();command("STATE");assert(Serial.output.find("\"motionMatch\":1")!=std::string::npos);
 // Verify serial snapshots still emit exactly the original calibration rows.
 Serial.output.clear();command("FRETS");assert(Serial.output.find("F 1|100.0|90.0|")!=std::string::npos);

 // Full note sequencing must keep working with the new pulse backend.
 for(int n=2;n<=12;n++){std::string cmd="SETFRETMM "+std::to_string(n)+" "+std::to_string(320-n*20);command(cmd.c_str());}
 for(auto song:{"PLAY 1 120","PLAY 9 120"}){
   Serial.output.clear();command(song);untilIdle();
   if(Serial.output.find("ERR ")!=std::string::npos){std::cerr<<song<<" failed\n"<<Serial.output;return 1;}
   assert(guitar::lateMax<=25);assert(guitar::homed&&guitar::neutral);
 }

 auto trialLimits=[](){command("MOTIONSET slideSpeed 1000");command("MOTIONSET slideAccel 5712.2");command("MOTIONSET pressSpeed 864");command("MOTIONSET pressAccel 2000");command("MOTIONSET followSpeed 864");command("MOTIONSET followAccel 2000");command("MOTIONSET songSpeedPct 100");};
 unsigned beforeWrites=Preferences::writes;
 float oldSpeed=guitar::cfg(guitar::SLIDE_SPEED);
 command("MOTIONBEGIN 1");assert(guitar::motionTrialActive);trialLimits();assert(Preferences::writes==beforeWrites);
 command("MOTIONEND 1");assert(!guitar::motionTrialActive&&guitar::cfg(guitar::SLIDE_SPEED)==oldSpeed);assert(guitar::motionPassedMask()==1);
 command("MOTIONBEGIN 2");trialLimits();command("MOTIONEND 1");assert(guitar::motionPassedMask()==3);assert(Preferences::writes==beforeWrites);
 command("MOTIONAPPLY");assert(guitar::cfg(guitar::SLIDE_SPEED)==1000&&guitar::cfg(guitar::PRESS_SPEED)==864&&guitar::cfg(guitar::PRESS_ACCEL)==2000&&guitar::cfg(guitar::SONG_SPEED)==100);assert(Preferences::writes==beforeWrites+7);
 beforeWrites=Preferences::writes;
 command("MOTIONBEGIN 1");command("MOTIONSET pressSpeed 1200");command("STOP");command("MOTIONEND 1");assert(guitar::cfg(guitar::PRESS_SPEED)==864&&!guitar::motionTrialActive&&guitar::motionPassedMask()!=3);assert(Preferences::writes==beforeWrites);
 command("MOTIONBEGIN 1");command("MOTIONSET pressSpeed 1200");delay(4100);guitarLoop();assert(!guitar::motionTrialActive&&guitar::cfg(guitar::PRESS_SPEED)==864);assert(Preferences::writes==beforeWrites);
 std::cout<<"PASS actual controller: unreduced settings, calibration preservation, pulse-counter Home, neutral, combined fret changes, press/release, STOP, fret snapshot, Twinkle / Happy Birthday, RAM-only trials, guarded Apply, cancel/watchdog restoration\n";
}
