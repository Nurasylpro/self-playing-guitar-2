#include "pulse_engine.h"
#include <FastAccelStepper.h>
#include <FasTimed.h>
#ifndef DIAGNOSTIC_NATIVE
#include <driver/pulse_cnt.h>
#include <soc/pcnt_periph.h>
#include <hal/gpio_ll.h>
#include <soc/gpio_struct.h>
#include <esp_rom_gpio.h>
struct DiagnosticPcntUnit {void* group;portMUX_TYPE lock;int unit_id;};
struct DiagnosticPcntChannel {DiagnosticPcntUnit* unit;int channel_id;};
static pcnt_unit_handle_t counters[2]={};
static bool attachCounter(int i,int step,int dir){
 pcnt_unit_config_t u={};u.low_limit=-16000;u.high_limit=16000;
 if(pcnt_new_unit(&u,&counters[i])!=ESP_OK)return false;
 pcnt_chan_config_t c={};c.edge_gpio_num=-1;c.level_gpio_num=-1;
 pcnt_channel_handle_t ch;
 if(pcnt_new_channel(counters[i],&c,&ch)!=ESP_OK)return false;
 if(pcnt_channel_set_edge_action(ch,PCNT_CHANNEL_EDGE_ACTION_INCREASE,PCNT_CHANNEL_EDGE_ACTION_HOLD)!=ESP_OK)return false;
 if(pcnt_channel_set_level_action(ch,PCNT_CHANNEL_LEVEL_ACTION_KEEP,PCNT_CHANNEL_LEVEL_ACTION_INVERSE)!=ESP_OK)return false;
 auto* internal=reinterpret_cast<DiagnosticPcntChannel*>(ch);
 int unit=internal->unit->unit_id,channel=internal->channel_id;
 gpio_ll_input_enable(&GPIO,(gpio_num_t)step);gpio_ll_input_enable(&GPIO,(gpio_num_t)dir);
 esp_rom_gpio_connect_in_signal(step,pcnt_periph_signals.groups[0].units[unit].channels[channel].pulse_sig,false);
 esp_rom_gpio_connect_in_signal(dir,pcnt_periph_signals.groups[0].units[unit].channels[channel].control_sig,false);
 return pcnt_unit_enable(counters[i])==ESP_OK&&pcnt_unit_clear_count(counters[i])==ESP_OK&&pcnt_unit_start(counters[i])==ESP_OK;
}
static int readCounter(int i){int value=0;pcnt_unit_get_count(counters[i],&value);return value;}
#endif
namespace pulses {
static FastAccelStepperEngine engine;
static FastAccelStepper *axes[2]={nullptr,nullptr};
static int32_t position[2]={0,0};
static int16_t previous[2]={0,0};
static int polarity[2]={1,1};
static FasTimed<2,64> trajectory(engine);
static bool fault=false;
static const char* faultReason="none";
static uint32_t cursor=0,total=0,chunkIndex=0,chunkCount=0;
static int32_t from[2],to[2],queued[2];
static motion::CruisePlan shape;
static bool shaped=false;
// Step-aligned feeder. Chunk boundaries sit exactly on the planned times of
// the axis with the most steps (the lead axis), so its step interval follows
// the S-curve smoothly instead of dithering between n and n+1 steps per
// fixed time slice. Times are driver ticks (TICKS_PER_S); main loop only.
constexpr uint32_t DRIVER_PER_TICK=uint32_t(uint64_t(motion::TICK_US)*TICKS_PER_S/1000000);
constexpr uint32_t CHUNK_TARGET=TICKS_PER_S/2000;   // ~0.5 ms of queued motion per chunk
constexpr uint32_t CHUNK_MAX=65535;                 // one queue command's tick field
constexpr int32_t CHUNK_MAX_STEPS=100;
static uint64_t endTicks=0,issuedTicks=0;
static uint8_t lead=0;
static int32_t leadTotal=0,otherTotal=0,nextLead=1,leadDone=0,otherDone=0;
static bool planned=false;
static void feed();
static Trigger guard=NONE;
static bool active=false,hit=false,finished=false,towardHome=false;
static Diagnostics metrics;
static uint32_t lastFeedUs=0,moveStartedUs=0;
static bool feedTimeValid=false;
struct FeedMeasurement {
 uint32_t entered;
 FeedMeasurement():entered(micros()){
  if(feedTimeValid)metrics.maxServiceGapUs=std::max(metrics.maxServiceGapUs,uint32_t(entered-lastFeedUs));
  lastFeedUs=entered;feedTimeValid=true;++metrics.feedCalls;
 }
 ~FeedMeasurement(){metrics.maxFeedRuntimeUs=std::max(metrics.maxFeedRuntimeUs,uint32_t(micros()-entered));}
};
static void count(){for(int i=0;i<2;i++){if(!axes[i])continue;int now=
#ifdef DIAGNOSTIC_NATIVE
 axes[i]->readPulseCounter();
#else
 readCounter(i);
#endif
 int delta=now-previous[i];if(delta>8000)delta-=16000;if(delta<-8000)delta+=16000;position[i]+=polarity[i]*delta;previous[i]=now;}}
static bool halt(){
 count();for(auto* a:axes)if(a)a->forceStopAndNewPosition(0);
 uint32_t at=millis();while((axes[0]->isRunning()||axes[1]->isRunning())&&millis()-at<250){count();delay(1);}
 count();if(active)metrics.elapsedMoveUs=uint32_t(micros()-moveStartedUs);active=false;feedTimeValid=false;
 if(axes[0]->isRunning()||axes[1]->isRunning()){
  metrics.stopTimedOut=true;faultReason="hardware stop timeout";fault=true;
  return false; // Never rebase a queue position while pulses may still run.
 }
 for(int i=0;i<2;i++)axes[i]->setCurrentPosition(position[i]);
 return true;
}
bool begin(){
 pinMode(HOME_PIN,INPUT_PULLUP);pinMode(SLIDE_EN,OUTPUT);pinMode(PRESS_EN,OUTPUT);digitalWrite(SLIDE_EN,HIGH);digitalWrite(PRESS_EN,HIGH);
 engine.init();axes[0]=engine.stepperConnectToPin(SLIDE_STEP);axes[1]=engine.stepperConnectToPin(PRESS_STEP);
 if(!axes[0]||!axes[1])return false;
 // FastAccelStepper owns STEP only. Direction changes happen only after
 // both peripherals have drained, outside the synchronized timed stream.
 pinMode(SLIDE_DIR,OUTPUT);pinMode(PRESS_DIR,OUTPUT);
 digitalWrite(SLIDE_DIR,LOW);digitalWrite(PRESS_DIR,HIGH);
 #ifdef DIAGNOSTIC_NATIVE
 return axes[0]->attachToPulseCounter(6,-16000,16000)&&axes[1]->attachToPulseCounter(7,-16000,16000);
#else
 return attachCounter(0,SLIDE_STEP,SLIDE_DIR)&&attachCounter(1,PRESS_STEP,PRESS_DIR);
#endif
}
void stop(){bool stopped=true;if(axes[0]&&axes[1])stopped=halt();finished=hit=false;if(stopped)fault=false;}
Snapshot snapshot(){
 if(!axes[0]||!axes[1])return {0,0,false,false,false};
 count();
 if(active){bool low=digitalRead(HOME_PIN)==LOW;
 if((guard==SWITCH_LOW&&low)||(guard==SWITCH_HIGH&&!low)||(guard==GUARD_HOME&&towardHome&&low)){halt();hit=true;finished=true;}
 else {feed();if(!fault&&planned&&!trajectory.isBusy()&&!axes[0]->isRunning()&&!axes[1]->isRunning()){count();metrics.elapsedMoveUs=uint32_t(micros()-moveStartedUs);active=false;feedTimeValid=false;finished=true;}}}
 return {position[0],position[1],active,finished,hit,fault};
}
void setPosition(int32_t a,int32_t b){count();position[0]=a;position[1]=b;axes[0]->setCurrentPosition(a);axes[1]->setCurrentPosition(b);}
const char* errorReason(){return faultReason;}
void acknowledge(){finished=hit=false;}
Diagnostics diagnostics(){
 Diagnostics result=metrics;
 result.elapsedMoveUs=active?uint32_t(micros()-moveStartedUs):metrics.elapsedMoveUs;
 result.acceptedThroughUs=cursor*motion::TICK_US;
 result.acceptedChunks=chunkIndex;result.totalChunks=chunkCount;
 for(int i=0;i<2;i++)if(axes[i])result.queueEntries[i]=axes[i]->queueEntries();
 return result;
}
bool resetDiagnostics(){
 if(active||(axes[0]&&axes[0]->isRunning())||(axes[1]&&axes[1]->isRunning()))return false;
 metrics=Diagnostics{};feedTimeValid=false;cursor=total=chunkIndex=chunkCount=0;return true;
}

// Normalized progress (Q32) at an exact driver tick.
static int64_t progressAt(uint64_t t){
 if(t>=endTicks)return motion::ONE;
 if(!shaped){
  uint64_t span=endTicks;while(span>=(uint64_t(1)<<32)){span>>=1;t>>=1;}
  return motion::progress(uint32_t(t),uint32_t(span));
 }
 for(uint8_t i=0;i<shape.count;++i){
  const auto& p=shape.phases[i];
  uint64_t length=uint64_t(p.ticks)*DRIVER_PER_TICK;
  if(t>=length){t-=length;continue;}
  while(length>=(uint64_t(1)<<32)){length>>=1;t>>=1;}
  int64_t u=int64_t((t<<30)/length);
  int64_t value=p.c[3];
  value=p.c[2]+((value*u)>>30);value=p.c[1]+((value*u)>>30);value=p.c[0]+((value*u)>>30);
  return value<0?0:value>motion::ONE?motion::ONE:value;
 }
 return motion::ONE;
}
// Earliest tick >= from at which lead step k (1-based) is due. Matches
// motion::position() rounding: step k is due once progress*N >= k-1/2.
static uint64_t leadStepTime(int32_t k,uint64_t from){
 uint64_t twice=uint64_t(leadTotal)*2;
 int64_t threshold=int64_t(((uint64_t(2*int64_t(k)-1)<<32)+twice-1)/twice);
 if(progressAt(from)>=threshold)return from;
 uint64_t lo=from,width=CHUNK_TARGET/2,hi=lo+width;
 while(hi<endTicks&&progressAt(hi)<threshold){lo=hi;width<<=1;hi=lo+width;}
 if(hi>endTicks)hi=endTicks;
 while(hi-lo>1){uint64_t mid=lo+(hi-lo)/2;if(progressAt(mid)>=threshold)hi=mid;else lo=mid;}
 return hi;
}
// Longest legal wait toward a deadline: never leave a remainder too short to queue.
static uint64_t waitUntil(uint64_t at,uint64_t deadline){
 uint64_t wait=deadline-at;
 return at+(wait>CHUNK_MAX?std::min<uint64_t>(CHUNK_MAX,wait-MIN_CMD_TICKS):wait);
}
static void feedFault(const char* reason){faultReason=reason;fault=true;halt();finished=true;}

static void feed(){
 if(fault)return;
 FeedMeasurement measure;
 for(int budget=0;budget<64&&!planned;budget++){
  const uint64_t at=issuedTicks;
  int32_t leadCount=0;uint64_t endAt;
  if(nextLead<=leadTotal){
   uint64_t due=leadStepTime(nextLead,at);
   if(due-at>=MIN_CMD_TICKS)endAt=waitUntil(at,due);   // quiet gap before the next step
   else{
    // The chunk starts with step nextLead and ends exactly when a later step is due.
    int32_t last;uint64_t target=at+CHUNK_TARGET;
    if(target>=endTicks)last=leadTotal+1;
    else last=motion::position(0,leadTotal,progressAt(target))+1;
    last=std::min(std::max(last,nextLead+1),nextLead+CHUNK_MAX_STEPS);
    if(last>leadTotal)last=nextLead<leadTotal?leadTotal:leadTotal+1;  // the final step gets its own tail
    endAt=last<=leadTotal?leadStepTime(last,at):endTicks;
    if(endAt<at+MIN_CMD_TICKS||endAt-at>CHUNK_MAX){
     // Very slow or uneven spacing: emit one step now, then wait in legal pieces.
     last=nextLead+1;
     uint64_t next=nextLead<leadTotal?leadStepTime(nextLead+1,at):endTicks;
     endAt=std::min<uint64_t>(std::max<uint64_t>(next,at+MIN_CMD_TICKS),at+CHUNK_MAX);
     if(next>endAt&&next-endAt<MIN_CMD_TICKS)endAt=next-MIN_CMD_TICKS;
    }
    leadCount=last-nextLead;
   }
  }else{
   if(endTicks<at+MIN_CMD_TICKS&&otherDone==otherTotal){planned=true;break;}
   endAt=endTicks>=at+MIN_CMD_TICKS?waitUntil(at,endTicks):at+MIN_CMD_TICKS;
  }
  int32_t otherTarget=otherTotal==0||endAt>=endTicks?otherTotal:motion::position(0,otherTotal,progressAt(endAt));
  int32_t otherCount=std::max<int32_t>(0,otherTarget-otherDone);
  if(leadCount>128||otherCount>128){feedFault("waypoint exceeds step capacity");return;}
  int16_t delta[2];delta[lead]=int16_t(leadCount);delta[1-lead]=int16_t(otherCount);
  uint32_t before=trajectory.actualTicks();
  auto result=trajectory.addDelta(delta,uint16_t(endAt-at));
  if(result==TimedAdd::Rejected)break;
  if(result!=TimedAdd::Ok){feedFault("waypoint timing rejected");return;}
  issuedTicks+=uint32_t(trajectory.actualTicks()-before);
  nextLead+=leadCount;leadDone+=leadCount;otherDone+=otherCount;++chunkIndex;
  for(int i=0;i<2;i++){int32_t done=i==lead?leadDone:otherDone;queued[i]=to[i]>=from[i]?from[i]+done:from[i]-done;}
  cursor=uint32_t(std::min<uint64_t>(total,issuedTicks/DRIVER_PER_TICK));
 }
 auto status=trajectory.pump();
 if(status==TimedStatus::Error||status==TimedStatus::Underrun||status==TimedStatus::Stopped){faultReason=status==TimedStatus::Underrun?"pulse queue underrun":status==TimedStatus::Stopped?"external stop":"pulse queue rejected a command";fault=true;halt();finished=true;}
}
void start(int32_t a,int32_t b,float seconds,bool sr,bool pr,Trigger trigger,const motion::CruisePlan* curve){
 count();fault=false;faultReason="none";
 if(axes[0]->isRunning()||axes[1]->isRunning()){faultReason="previous motion still running";fault=true;halt();finished=true;return;}
 // Every local queue uses positive counts. Physical direction is fixed for
 // this complete monotonic move, so no driver-inserted direction pauses can
 // alter one axis timeline. Global position comes from emitted pulse counters.
 digitalWrite(SLIDE_DIR,(a>=position[0]?sr:!sr)?HIGH:LOW);
 digitalWrite(PRESS_DIR,(b>=position[1]?!pr:pr)?HIGH:LOW);
 delayMicroseconds(5);
 axes[0]->setCurrentPosition(0);axes[1]->setCurrentPosition(0);
 polarity[0]=sr?1:-1;polarity[1]=pr?-1:1;
 for(int i=0;i<2;i++){axes[i]->resumeCommands();axes[i]->setSpeedInHz(200000);axes[i]->setAcceleration(2000000000);if(!trajectory.addAxis(i,axes[i])){faultReason="axis not ready for timed motion";fault=true;halt();finished=true;return;}}
 trajectory.syncFromSteppers();cursor=0;shaped=curve&&curve->count;if(shaped)shape=*curve;
 total=shaped?shape.ticks:uint32_t(ceilf(seconds*1000000/motion::TICK_US));if(!total)total=1;
 chunkIndex=0;chunkCount=std::max(uint32_t(1),total/10);
 if(uint64_t(total)*motion::TICK_US*TICKS_PER_S/1000000<MIN_CMD_TICKS){faultReason="move duration below hardware minimum";fault=true;halt();finished=true;return;}
 for(int i=0;i<2;i++){from[i]=queued[i]=position[i];}to[0]=a;to[1]=b;
 int32_t span0=abs(a-position[0]),span1=abs(b-position[1]);
 lead=span1>span0?1:0;leadTotal=std::max(span0,span1);otherTotal=std::min(span0,span1);
 endTicks=uint64_t(total)*DRIVER_PER_TICK;issuedTicks=0;nextLead=1;leadDone=otherDone=0;planned=false;
 guard=trigger;towardHome=a<position[0];hit=finished=false;active=true;
 moveStartedUs=micros();metrics.elapsedMoveUs=0;feedTimeValid=false;feed();
}
}
