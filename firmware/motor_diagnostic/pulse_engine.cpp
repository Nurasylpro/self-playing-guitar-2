#include "pulse_engine.h"
#include <FastAccelStepper.h>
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
static Trigger guard=NONE;
static bool active=false,hit=false,finished=false,towardHome=false;
static void count(){for(int i=0;i<2;i++){if(!axes[i])continue;int now=
#ifdef DIAGNOSTIC_NATIVE
 axes[i]->readPulseCounter();
#else
 readCounter(i);
#endif
 int delta=now-previous[i];if(delta>8000)delta-=16000;if(delta<-8000)delta+=16000;position[i]+=polarity[i]*delta;previous[i]=now;}}
static void halt(){
 count();for(auto* a:axes)if(a)a->forceStopAndNewPosition(0);
 uint32_t at=millis();while((axes[0]->isRunning()||axes[1]->isRunning())&&millis()-at<250){count();delay(1);}
 count();for(int i=0;i<2;i++)axes[i]->setCurrentPosition(position[i]);active=false;
}
bool begin(){
 pinMode(HOME_PIN,INPUT_PULLUP);pinMode(SLIDE_EN,OUTPUT);pinMode(PRESS_EN,OUTPUT);digitalWrite(SLIDE_EN,HIGH);digitalWrite(PRESS_EN,HIGH);
 engine.init();axes[0]=engine.stepperConnectToPin(SLIDE_STEP);axes[1]=engine.stepperConnectToPin(PRESS_STEP);
 if(!axes[0]||!axes[1])return false;
 axes[0]->setDirectionPin(SLIDE_DIR,true);axes[1]->setDirectionPin(PRESS_DIR,true);
 #ifdef DIAGNOSTIC_NATIVE
 return axes[0]->attachToPulseCounter(6,-16000,16000)&&axes[1]->attachToPulseCounter(7,-16000,16000);
#else
 return attachCounter(0,SLIDE_STEP,SLIDE_DIR)&&attachCounter(1,PRESS_STEP,PRESS_DIR);
#endif
}
void stop(){if(axes[0]&&axes[1])halt();finished=hit=false;}
Snapshot snapshot(){
 if(!axes[0]||!axes[1])return {0,0,false,false,false};count();
 if(active){bool low=digitalRead(HOME_PIN)==LOW;
 if((guard==SWITCH_LOW&&low)||(guard==SWITCH_HIGH&&!low)||(guard==GUARD_HOME&&towardHome&&low)){halt();hit=true;finished=true;}
 else if(!axes[0]->isRunning()&&!axes[1]->isRunning()){count();active=false;finished=true;}}
 return {position[0],position[1],active,finished,hit};
}
void setPosition(int32_t a,int32_t b){count();position[0]=a;position[1]=b;axes[0]->setCurrentPosition(a);axes[1]->setCurrentPosition(b);}
void acknowledge(){finished=hit=false;}
bool startFast(int32_t a,int32_t b,float hz,float accel,float rampMs,bool sr,bool pr,Trigger trigger,bool slide){
 count();if(axes[0]->isRunning()||axes[1]->isRunning())return false;
 axes[0]->setDirectionPin(SLIDE_DIR,sr);axes[1]->setDirectionPin(PRESS_DIR,!pr);polarity[0]=sr?1:-1;polarity[1]=pr?-1:1;
 auto* axis=axes[slide?0:1];if(axis->setSpeedInHz(uint32_t(hz))||axis->setAcceleration(int32_t(accel)))return false;
 double t=rampMs/1000.0;axis->setLinearAcceleration(uint32_t(std::max(1.0,accel*t*t/6.0)));
 guard=trigger;towardHome=a<position[0];hit=finished=false;
 if(int(axis->moveTo(slide?a:b))!=0)return false;
 active=true;return true;
}
}
