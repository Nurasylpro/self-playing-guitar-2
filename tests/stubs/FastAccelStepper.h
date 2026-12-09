#pragma once
#include "Arduino.h"
// API double for controller logic only: NOT a library timing/performance simulation.
class FastAccelStepper {
 public:
 int counter=0; int step=0,dir=0;bool highUp=true;int32_t pos=0,target=0;uint32_t hz=100;double fraction=0;
 bool attachToPulseCounter(int,int,int){return true;} int16_t readPulseCounter(){return counter;} void setDirectionPin(int pin,bool high=true){dir=pin;highUp=high;}
 int setSpeedInHz(uint32_t v){hz=v;return v>200000;}
 int setAcceleration(int32_t a){return a<=0;}
 void setLinearAcceleration(uint32_t){}
 int moveTo(int32_t value){fraction=0;target=value;digitalWrite(dir,((target>pos)==highUp)?HIGH:LOW);return 0;}
 bool isRunning(){return pos!=target;}
 int32_t getCurrentPosition(){return pos+(isRunning()?6400:0);}
 void setCurrentPosition(int32_t p){pos=target=p;}
 void forceStopAndNewPosition(int32_t p){pos=target=p;}
 void tick(){fraction+=hz*50.0/1000000;while(fraction>=1&&pos!=target){fraction-=1;counter+=digitalRead(dir)==HIGH?1:-1;if(counter>=16000||counter<=-16000)counter=0;digitalWrite(step,HIGH);digitalWrite(step,LOW);pos+=target>pos?1:-1;}}
};
class FastAccelStepperEngine {
 inline static FastAccelStepper axes[2];inline static int count=0;
 static void tick(){for(int i=0;i<count;i++)axes[i].tick();}
 public:void init(){count=0;testTimer=tick;}
 FastAccelStepper* stepperConnectToPin(int pin){auto* a=&axes[count++];a->step=pin;return a;}
};


