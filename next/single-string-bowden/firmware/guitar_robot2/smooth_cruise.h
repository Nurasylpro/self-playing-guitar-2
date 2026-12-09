#pragma once
#include "motion_math.h"

namespace motion {
struct CruisePhase { uint32_t ticks; int64_t c[4]; };
struct CruisePlan { CruisePhase phases[7]{}; uint32_t ticks=0; uint8_t count=0; float seconds=0; };

// Seven-phase jerk-limited S-curve. Normalized speed/acceleration constrain BOTH axes.
// Quantize phase lengths first, then solve jerk again so derivative continuity is preserved.
inline CruisePlan cruise(int32_t ds,int32_t dp,float smm,float pdeg,float sv,float pv,float sa,float pa,float rampMs){
  CruisePlan plan;
  double ns=fabs(double(ds)),np=fabs(double(dp));
  if((!ds&&!dp)||std::max(ns,np)>1000000)return plan;
  double v=1e20,a=1e20;
  if(ds){v=std::min(v,double(sv*smm)/ns);a=std::min(a,double(sa*smm)/ns);}
  if(dp){v=std::min(v,double(pv*pdeg)/np);a=std::min(a,double(pa*pdeg)/np);}
  v=std::min(v,double(MAX_STEP_RATE)/std::max(ns,np));
  double tj=rampMs/1000.0,j=a/tj,ta=0,tv=0;
  if(v/a>=tj)ta=v/a-tj;else tj=sqrt(v/j);
  if(v*(2*tj+ta)<=1)tv=1/v-(2*tj+ta);
  else{
    tj=rampMs/1000.0;
    if(1<2*j*tj*tj*tj){tj=cbrt(1/(2*j));ta=0;}
    else ta=(sqrt(tj*tj+4/a)-3*tj)/2;
  }
  const double tick=TICK_US/1000000.0;
  tj=ceil(tj/tick)*tick;ta=ta>1e-12?ceil(ta/tick)*tick:0;tv=tv>1e-12?ceil(tv/tick)*tick:0;
  double total=4*tj+2*ta+tv;
  if(total<.03){double f=.03/total;tj=ceil(tj*f/tick)*tick;ta=ta?ceil(ta*f/tick)*tick:0;tv=tv?ceil(tv*f/tick)*tick:0;}
  j=1/(tj*(tj+ta)*(2*tj+ta+tv));
  double durations[7]={tj,ta,tj,tv,tj,ta,tj},jerks[7]={j,0,-j,0,-j,0,j};
  double pos=0,vel=0,acc=0;
  uint64_t totalTicks=0;
  for(int i=0;i<7;++i){
    double t=durations[i];if(t<=0)continue;
    uint64_t phaseTicks=uint64_t(llround(t/tick));if(phaseTicks>=UINT32_MAX)return CruisePlan{};
    auto& phase=plan.phases[plan.count++];phase.ticks=uint32_t(phaseTicks);totalTicks+=phase.ticks;
    double coefficients[4]={pos,vel*t,.5*acc*t*t,jerks[i]*t*t*t/6};
    for(int k=0;k<4;++k)phase.c[k]=int64_t(llround(coefficients[k]*ONE));
    pos+=vel*t+.5*acc*t*t+jerks[i]*t*t*t/6;
    vel+=acc*t+.5*jerks[i]*t*t;acc+=jerks[i]*t;
  }
  if(totalTicks>=UINT32_MAX)return CruisePlan{};
  plan.ticks=uint32_t(totalTicks);plan.seconds=float(totalTicks*tick);return plan;
}

// Fastest single-axis stroke (press): full acceleration at once, top speed if
// the stroke is long enough, full deceleration. No S-curve ramp. Same phase
// format as cruise(), so the pulse engine plays it unchanged.
inline CruisePlan trapezoid(int32_t steps,float stepsPerUnit,float speed,float accel){
  CruisePlan plan;
  double n=fabs(double(steps));
  if(!steps||n>1000000||!(speed>0)||!(accel>0))return plan;
  double v=std::min(double(speed)*stepsPerUnit,double(MAX_STEP_RATE))/n,a=double(accel)*stepsPerUnit/n;
  double ta,tv=0;
  if(v*v/a<=1){ta=v/a;tv=1/v-v/a;}else ta=sqrt(1/a);
  const double tick=TICK_US/1000000.0;
  ta=ceil(ta/tick)*tick;tv=tv>1e-12?ceil(tv/tick)*tick:0;
  if(2*ta+tv<.03){double f=.03/(2*ta+tv);ta=ceil(ta*f/tick)*tick;tv=tv?ceil(tv*f/tick)*tick:0;}
  // Rounding only lengthens phases; solve acceleration again so the stroke ends exactly.
  a=1/(ta*(ta+tv));
  double durations[3]={ta,tv,ta},accs[3]={a,0,-a},pos=0,vel=0;
  uint64_t totalTicks=0;
  for(int i=0;i<3;++i){
    double t=durations[i];if(t<=0)continue;
    uint64_t phaseTicks=uint64_t(llround(t/tick));if(phaseTicks>=UINT32_MAX)return CruisePlan{};
    auto& phase=plan.phases[plan.count++];phase.ticks=uint32_t(phaseTicks);totalTicks+=phase.ticks;
    double coefficients[4]={pos,vel*t,.5*accs[i]*t*t,0};
    for(int k=0;k<4;++k)phase.c[k]=int64_t(llround(coefficients[k]*ONE));
    pos+=vel*t+.5*accs[i]*t*t;vel+=accs[i]*t;
  }
  if(totalTicks>=UINT32_MAX)return CruisePlan{};
  plan.ticks=uint32_t(totalTicks);plan.seconds=float(totalTicks*tick);return plan;
}

inline __attribute__((always_inline)) int64_t cruiseProgress(const CruisePlan& plan,uint32_t tick){
  if(tick>=plan.ticks)return ONE;
  uint32_t local=tick;
  for(uint8_t i=0;i<plan.count;++i){
    const auto& p=plan.phases[i];
    if(local>=p.ticks){local-=p.ticks;continue;}
    int64_t u=(int64_t(local)<<30)/p.ticks;
    int64_t value=p.c[3];
    value=p.c[2]+((value*u)>>30);value=p.c[1]+((value*u)>>30);value=p.c[0]+((value*u)>>30);
    return value<0?0:value>ONE?ONE:value;
  }
  return ONE;
}
} // namespace motion
