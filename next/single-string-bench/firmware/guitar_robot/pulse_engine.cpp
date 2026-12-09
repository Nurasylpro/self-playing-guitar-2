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
 else {feed();if(!fault&&cursor>=total&&!trajectory.isBusy()&&!axes[0]->isRunning()&&!axes[1]->isRunning()){count();metrics.elapsedMoveUs=uint32_t(micros()-moveStartedUs);active=false;feedTimeValid=false;finished=true;}}}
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

static void feed(){
 if(fault)return;
 FeedMeasurement measure;
 for(int budget=0;budget<64&&cursor<total;budget++){
  // Spread the remainder across chunks; a tiny last tail is not a legal
  // hardware command and must never be retried as if the queue were full.
  uint32_t next=uint32_t(uint64_t(total)*(chunkIndex+1)/chunkCount);
  int64_t progress=shaped?motion::cruiseProgress(shape,next):motion::progress(next,total);
  int32_t target[2]={motion::position(from[0],to[0],progress),motion::position(from[1],to[1],progress)};
  int16_t delta[2];for(int i=0;i<2;i++){target[i]=to[i]>=from[i]?std::max(queued[i],target[i]):std::min(queued[i],target[i]);int d=target[i]-queued[i];if(abs(d)>128){faultReason="waypoint exceeds step capacity";fault=true;halt();finished=true;return;}delta[i]=abs(d);}
  uint32_t durationTicks=uint32_t(uint64_t(next-cursor)*motion::TICK_US*TICKS_PER_S/1000000);
  auto result=trajectory.addDelta(delta,uint16_t(durationTicks));
  if(result==TimedAdd::Rejected)break;
  if(result!=TimedAdd::Ok){faultReason="waypoint timing rejected";fault=true;halt();finished=true;return;}
  queued[0]=target[0];queued[1]=target[1];cursor=next;++chunkIndex;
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
 guard=trigger;towardHome=a<position[0];hit=finished=false;active=true;
 moveStartedUs=micros();metrics.elapsedMoveUs=0;feedTimeValid=false;feed();
}
}
