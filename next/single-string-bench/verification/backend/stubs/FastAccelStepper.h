#pragma once
#include "Arduino.h"
#include "naxis_sim_port.h"
#undef inline
#undef min
#undef max
#undef abs
#undef micros
#undef digitalWrite
#undef pinMode
#include <vector>
class FastAccelStepper:public SimPort{
 public:
 inline static std::vector<FastAccelStepper*> all; inline static bool testStuckRunning=false;
 int stepPin=0,dirPin=-1;bool configuredHigh=true;int32_t offset=0,rawCounter=0;uint32_t pipelineUntil=0;
 FastAccelStepper():SimPort(80,32) {all.push_back(this);}
 void setDirectionPin(int pin,bool high=true,uint16_t=0){dirPin=pin;configuredHigh=high;setInjectMode(InjectDirPauses);digitalWrite(pin,high?HIGH:LOW);}
 int setSpeedInHz(uint32_t value){return value>200000;}
 void setCurrentPosition(int32_t value){offset=value-position();}
 int32_t getCurrentPosition()const{return position()+offset+(isRunning()?6400:0);}
 bool isRunning()const{return testStuckRunning||!isQueueEmpty()||int32_t(pipelineUntil-millis())>0;}
 void forceStopAndNewPosition(int32_t value){forceStop();pipelineUntil=0;setCurrentPosition(value);}
 bool attachToPulseCounter(int,int,int){return true;}
 int16_t readPulseCounter(){return int16_t(rawCounter%16000);}
 void elapseUs(uint32_t us){
  int before=position();elapse(uint32_t(uint64_t(us)*TICKS_PER_S/1000000));
  int delta=position()-before,physicalDir=stepPin==32?33:19;
  rawCounter+=delta*(digitalRead(physicalDir)==HIGH?1:-1);
  // The RMT peripheral can still be busy after its software ring empties.
  if(delta||!isQueueEmpty())pipelineUntil=millis()+2;
 }
};
class FastAccelStepperEngine{
 public:
 void init(){}
 FastAccelStepper* stepperConnectToPin(int pin){auto* axis=new FastAccelStepper;axis->stepPin=pin;return axis;}
 AqeResultCode synchronizedStart(FastAccelStepper** steppers,uint8_t n){
  for(int i=0;i<n;i++){auto rc=steppers[i]->addQueueEntry(nullptr,true);if(rc!=AqeResultCode::OK)return rc;}return AqeResultCode::OK;
 }
};

