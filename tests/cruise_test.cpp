#include "../firmware/guitar_robot/smooth_cruise.h"
#include <cassert>
#include <cmath>
#include <iostream>
int main(){
  unsigned checks=0;
  for(float ramp:{20.0f,80.0f,250.0f})for(int ds:{0,1,50,2000,6000})for(int dp:{0,-1,-1057,-8000}){
    if(!ds&&!dp)continue;
    auto p=motion::cruise(ds,dp,20,1600.0f/360,200,720,4000,14400,ramp);
    assert(p.count&&p.ticks&&p.seconds>=.03f);assert(motion::cruiseProgress(p,0)==0);assert(motion::cruiseProgress(p,p.ticks)==motion::ONE);
    double priorEnd=0,priorV=0,priorA=0;
    for(int i=0;i<p.count;++i){
      const auto& phase=p.phases[i];double t=phase.ticks*.00005,c[4];for(int k=0;k<4;++k)c[k]=double(phase.c[k])/motion::ONE;
      double vmax=1e20,amax=1e20;
      if(ds){vmax=std::min(vmax,200.0*20/std::abs(ds));amax=std::min(amax,4000.0*20/std::abs(ds));}
      if(dp){vmax=std::min(vmax,720.0*(1600.0/360)/std::abs(dp));amax=std::min(amax,14400.0*(1600.0/360)/std::abs(dp));}
      vmax=std::min(vmax,double(motion::MAX_STEP_RATE)/std::max(std::abs(ds),std::abs(dp)));
      double candidate=c[3]?-c[2]/(3*c[3]):0;
      for(double u:{0.0,1.0,std::max(0.0,std::min(1.0,candidate))}){
        double v=(c[1]+2*c[2]*u+3*c[3]*u*u)/t,a=(2*c[2]+6*c[3]*u)/(t*t);
        assert(v<=vmax*1.0001+.0001&&std::abs(a)<=amax*1.0001+.01);
      }
      assert(std::abs(c[0]-priorEnd)<3e-9);
      double v0=c[1]/t,a0=2*c[2]/(t*t);
      if(t>.001){assert(std::abs(v0-priorV)<.0001);assert(std::abs(a0-priorA)<.01);}
      priorEnd=c[0]+c[1]+c[2]+c[3];priorV=(c[1]+2*c[2]+3*c[3])/t;priorA=(2*c[2]+6*c[3])/(t*t);
    }
    assert(std::abs(priorEnd-1)<3e-9&&std::abs(priorV)<.0001&&std::abs(priorA)<.01);
    int distance=std::max(std::abs(ds),std::abs(dp));int64_t previous=0;
    for(uint32_t tick=1;tick<=p.ticks;++tick){
      auto s=motion::cruiseProgress(p,tick);assert(s+4>=previous&&s<=motion::ONE);
      int now=motion::position(0,distance,s),old=motion::position(0,distance,previous);
      assert(now-old<=1&&now-old>=0);previous=s;++checks;
    }
  }
  auto fast=motion::cruise(0,-1057,20,1600.0f/360,200,720,4000,14400,80);
  auto old=motion::duration(0,-1057,20,1600.0f/360,200,720,4000,14400);
  assert(fast.seconds<old*.9f);
  assert(motion::cruise(2000000,0,20,1600.0f/360,100,360,1000,3600,80).count==0);
  std::cout<<"PASS smooth-cruise continuity, speed/acceleration limits, synchronized steps ("<<checks<<" ticks); press "<<old<<" -> "<<fast.seconds<<" s\n";
}
