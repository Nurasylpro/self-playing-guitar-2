#include "Arduino.h"
#include "pulse_engine.cpp"
#include <cassert>
#include <iostream>
TestSerial Serial;uint64_t testUs=0;void (*testTimer)()=nullptr;int pins[40]={};
uint32_t millis(){return testUs/1000;}uint32_t micros(){return testUs;}
void pinMode(int,int){}int digitalRead(int p){return pins[p];}void digitalWrite(int p,int v){pins[p]=v;}
void delayMicroseconds(uint32_t){}
void delay(uint32_t ms){for(uint32_t k=0;k<ms;k++){testUs+=1000;for(auto* a:FastAccelStepper::all)a->elapseUs(1000);}}
int existing_backend_tests(){
 pins[13]=HIGH;assert(pulses::begin());
 for(bool sr:{false,true})for(bool pr:{false,true})for(bool shaped:{false,true})for(int32_t distance:{20,1000,-1000,5600,-5600}){
  pulses::setPosition(0,0);auto c=motion::cruise(distance,-3*distance,20,1600.0/360,700,5600,3998.54,31500,80);
  float seconds=shaped?c.seconds:motion::duration(distance,-3*distance,20,1600.0/360,700,5600,3998.54,31500);
  pulses::start(distance,-3*distance,seconds,sr,pr,pulses::NONE,shaped?&c:nullptr);
  int iterations=0;auto s=pulses::snapshot();
  while(s.running&&!s.fault){delay(4);s=pulses::snapshot();if(++iterations==10000){std::cerr<<"HANG distance="<<distance<<" shaped="<<shaped<<" cursor="<<pulses::cursor<<"/"<<pulses::total<<" queues="<<pulses::axes[0]->queueEntries()<<","<<pulses::axes[1]->queueEntries()<<" running="<<pulses::axes[0]->isRunning()<<","<<pulses::axes[1]->isRunning()<<"\n";return 2;}}
  if(s.fault){std::cerr<<"Actual adapter fault: shape="<<shaped<<" distance="<<distance<<" cursor="<<pulses::cursor<<"\n";return 1;}
  assert(s.done&&s.slide==distance&&s.press==-3*distance);assert(!pulses::axes[0]->isRunning()&&!pulses::axes[1]->isRunning());pulses::acknowledge();
 }

 // A genuine service gap is still a fault, rather than being ignored.
 pulses::setPosition(0,0);auto c=motion::cruise(5600,-16800,20,1600.0/360,700,5600,3998.54,31500,80);
 pulses::start(5600,-16800,c.seconds,false,false,pulses::NONE,&c);
 delay(100);auto failed=pulses::snapshot();assert(failed.fault&&!failed.running);
 assert(std::string(pulses::errorReason()).find("underrun")!=std::string::npos);
 pulses::stop();assert(!pulses::snapshot().fault);
 pulses::start(100,-300,.3,false,false,pulses::NONE);
 for(int i=0;i<200&&pulses::snapshot().running;i++){delay(4);}
 assert(!pulses::snapshot().fault&&pulses::snapshot().done);
 // Unexpected home switch still stops motion even with a buffered stream.
 pins[13]=HIGH;auto prior=pulses::snapshot();pulses::start(prior.slide-1000,prior.press,.5,false,false,pulses::GUARD_HOME);
 delay(4);pins[13]=LOW;auto triggered=pulses::snapshot();assert(triggered.triggered&&!triggered.running);pulses::stop();pins[13]=HIGH;
 std::cout<<"PASS actual FastAccelStepper adapter: streamed finite queues, direction changes, both profiles, physical pulse totals\n";
 return 0;
}

int main(){
 assert(existing_backend_tests()==0);
 auto d=pulses::diagnostics();
 assert(d.feedCalls>0&&d.maxServiceGapUs>=100000);
 std::cout<<"observed max feeder gap us="<<d.maxServiceGapUs<<"; calls="<<d.feedCalls<<"\n";
 assert(pulses::resetDiagnostics());
 pulses::start(200,-600,.5,false,false,pulses::NONE);
 assert(!pulses::resetDiagnostics());
 delay(4);assert(pulses::snapshot().running);
 delay(100);assert(pulses::snapshot().fault);
 d=pulses::diagnostics();assert(d.maxServiceGapUs>=100000);
 assert(d.elapsedMoveUs>=104000);
 pulses::stop();assert(!pulses::snapshot().fault);
 assert(pulses::resetDiagnostics());
 FastAccelStepper::testStuckRunning=true;
 pulses::stop();
 assert(pulses::snapshot().fault);
 assert(pulses::diagnostics().stopTimedOut);
 assert(std::string(pulses::errorReason())=="hardware stop timeout");
 FastAccelStepper::testStuckRunning=false;
 pulses::stop();assert(!pulses::snapshot().fault);
 assert(pulses::diagnostics().stopTimedOut); // Historical until explicit idle reset.
 assert(pulses::resetDiagnostics());assert(!pulses::diagnostics().stopTimedOut);
 std::cout<<"PASS feeder-gap instrumentation, idle-only reset, and stop-timeout fault latch\n";
}


