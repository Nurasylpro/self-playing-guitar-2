// Step-timing smoothness of the slider pulse stream (simulated driver queue).
// Counts abrupt changes between consecutive step intervals. A smooth S-curve
// changes the interval gradually; sudden 20-50 % jumps are what make a
// stepper buzz or growl even when the average speed is correct.
#include "Arduino.h"
#include "FastAccelStepper.h"
#include "../firmware/guitar_robot3/pulse_engine.cpp"
#include <cassert>
#include <iostream>
#include <vector>
TestSerial Serial;uint64_t testUs=0;void(*testTimer)()=nullptr;int pins[40]={};
uint32_t millis(){return uint32_t(testUs/1000);}uint32_t micros(){return uint32_t(testUs);}
void pinMode(int,int){}void digitalWrite(int p,int v){pins[p]=v;}
int digitalRead(int p){return p==13?HIGH:pins[p];}
void delayMicroseconds(uint32_t us){testUs+=us;}void delay(uint32_t ms){testUs+=uint64_t(ms)*1000;}

static std::vector<uint32_t> slideSteps;
static const SimPort* slidePort=nullptr;
static void onStep(const SimPort* port,uint32_t clock){if(port==slidePort)slideSteps.push_back(clock);}

struct Result{size_t steps;int over10,over25;double p99,worst;double seconds;};
static Result run(double mm,double speed,double accel,double rampMs,bool cruise){
  constexpr double stepsPerMm=1600/40.0;
  slideSteps.clear();
  auto s=pulses::snapshot();
  int32_t target=s.slide+int32_t(lround(mm*stepsPerMm));
  motion::CruisePlan plan;float seconds=0;
  if(cruise)plan=motion::cruise(target-s.slide,0,float(stepsPerMm),1600/360.f,float(speed),864,float(accel),2000,float(rampMs));
  else seconds=motion::duration(target-s.slide,0,float(stepsPerMm),1600/360.f,float(speed),864,float(accel),2000);
  pulses::start(target,s.press,cruise?plan.seconds:seconds,false,false,pulses::NONE,cruise?&plan:nullptr);
  for(int guard=0;guard<4000000;++guard){
    testUs+=50;for(auto* a:FastAccelStepper::all)a->elapseUs(50);
    auto now=pulses::snapshot();
    if(now.fault){std::cerr<<"pulse fault: "<<pulses::errorReason()<<"\n";std::exit(2);}
    if(now.done&&!now.running)break;
  }
  pulses::acknowledge();
  auto end=pulses::snapshot();
  assert(end.slide==target);
  assert(slideSteps.size()==size_t(std::abs(target-s.slide)));
  Result r{slideSteps.size(),0,0,0,0,0};
  std::vector<double> changes;
  for(size_t i=2;i<slideSteps.size();++i){
    double a=double(slideSteps[i-1]-slideSteps[i-2]),b=double(slideSteps[i]-slideSteps[i-1]);
    double c=std::abs(b-a)/std::max(a,b);changes.push_back(c);
    if(c>.10)++r.over10;if(c>.25)++r.over25;r.worst=std::max(r.worst,c);
  }
  std::sort(changes.begin(),changes.end());
  r.p99=changes.empty()?0:changes[size_t(changes.size()*.99)];
  r.seconds=double(slideSteps.back()-slideSteps.front())/TICKS_PER_S;
  return r;
}
static void report(const char* name,const Result& r){
  std::printf("%-34s steps %6zu  moving %.3f s  interval jumps >10%%: %5d  >25%%: %5d  p99 %.1f%%\n",
    name,r.steps,r.seconds,r.over10,r.over25,r.p99*100);
}
int main(){
  SimPort::stepHook()=onStep;
  assert(pulses::begin());
  slidePort=FastAccelStepper::all[0];
  pins[pulses::SLIDE_EN]=LOW;
  struct Case{const char* name;double mm,v,a,r;bool cruise;} cases[]={
    {"fret move 35 mm, quiet 400/3000",35,400,3000,80,true},
    {"long move 285 mm, quiet 400/3000",285,400,3000,80,true},
    {"fret move 35 mm, old 1000/5712",35,1000,5712.2,80,true},
    {"home-like seek 40 mm at 20 mm/s",40,20,1000,80,false},
    {"fine approach 3 mm at 2 mm/s",3,2,1000,80,false},
  };
  int worstOver25=0;
  for(auto& c:cases){auto r=run(c.mm,c.v,c.a,c.r,c.cruise);report(c.name,r);worstOver25=std::max(worstOver25,r.over25);}
#ifdef EXPECT_SMOOTH
  // A jerk-limited start/stop legitimately changes the first and last few
  // intervals a lot (~k^(-2/3)); everything else must be gradual.
  assert(worstOver25<=12);
  std::cout<<"PASS slider step intervals change gradually (no chunk dithering)\n";
#endif
}
