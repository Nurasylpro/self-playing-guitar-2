#include <cassert>
#include <iostream>
#include <algorithm>
#include "naxis_sim_port.h"
#include "FasTimed.h"
#undef min
#undef max
#include "smooth_cruise.h"
int main(){
 for(int distance: {1,10,1000,5600,-5600}){
 SimPort a(80,32),b(80,32);a.setAcceleration(2000000000);b.setAcceleration(2000000000);
 TestFastAccelStepperEngine engine;FasTimed<2,64,SimPort,TestFastAccelStepperEngine> p(engine);
 assert(p.addAxis(0,&a)&&p.addAxis(1,&b));p.syncFromSteppers();
 auto curve=motion::cruise(distance,-distance*3,20,1600.0/360,1000,8000,5712.2,45000,80);
 uint32_t cursor=0;int32_t queued[2]={0,0};int loops=0;
 do{
 for(int budget=0;budget<64&&cursor<curve.ticks;budget++){
 auto next=std::min(curve.ticks,cursor+10);auto progress=motion::cruiseProgress(curve,next);
 int32_t target[2]={motion::position(0,distance,progress),motion::position(0,-distance*3,progress)};
 int16_t d[2]={int16_t(target[0]-queued[0]),int16_t(target[1]-queued[1])};
 auto r=p.addDelta(d,uint16_t(uint64_t(next-cursor)*50*TICKS_PER_S/1000000));
 if(r==TimedAdd::Rejected)break;
 if(r!=TimedAdd::Ok){std::cerr<<"timing rejected at "<<cursor<<" distance "<<distance<<"\n";return 1;}
 cursor=next;queued[0]=target[0];queued[1]=target[1];
 }
 auto status=p.pump();if(status==TimedStatus::Error||status==TimedStatus::Underrun||status==TimedStatus::Stopped){std::cerr<<"FAULT status="<<int(status)<<" cursor="<<cursor<<" queued="<<a.queueEntries()<<","<<b.queueEntries()<<"\n";return 1;}
 a.elapse(TICKS_PER_S/250);b.elapse(TICKS_PER_S/250);assert(++loops<100000);
 }while(cursor<curve.ticks||p.isBusy());
 std::cerr<<"end "<<a.position()<<","<<b.position()<<" expected "<<distance<<","<<-distance*3<<" ticks "<<cursor<<"/"<<curve.ticks<<"\n";assert(a.position()==distance&&b.position()==-distance*3);assert(a.clock()==b.clock());std::cout<<distance<<" synchronized steps passed\n";
 }
}



