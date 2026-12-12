#pragma once
#include "Arduino.h"
extern bool testEncoderOnline;
float testEncoderAngle();
inline float (*testWireAngle)(int)=nullptr;
inline void (*testWireAdvance)(uint32_t)=nullptr;
inline bool testWireOnline[2]={true,true};
inline int testWireFailNext[2]={0,0};
inline uint8_t testWireStatus[2]={0x20,0x20};
inline int testWireGlitchNext[2]={0,0}; // corrupt the next N angle reads by +45 deg
class TwoWire {
 public:
  int bus=0,index=0,raw=0,reg=0,count=0;
  explicit TwoWire(int id=0):bus(id){}
  bool begin(int,int,uint32_t=400000){return true;}
  void setClock(int){}
  void setTimeOut(int){}
  void beginTransmission(int){}
  size_t write(int value){reg=value;return 1;}
  int endTransmission(bool=true){if(testWireAdvance)testWireAdvance(50);if(testWireFailNext[bus]>0){--testWireFailNext[bus];return 4;}return testEncoderOnline&&testWireOnline[bus]?0:1;}
  size_t requestFrom(uint8_t,size_t n,bool=true){
   if(testWireAdvance)testWireAdvance(50);
   if(!testEncoderOnline||!testWireOnline[bus]){count=0;return 0;}
   float a=std::fmod((testWireAngle?testWireAngle(bus):testEncoderAngle())+(testWireGlitchNext[bus]>0?(--testWireGlitchNext[bus],45.0f):0.0f),360.0f);if(a<0)a+=360;
   raw=int(a*4096.0f/360.0f)&4095;index=0;count=int(n);return n;
  }
  int available(){return count-index;}
  int read(){
   if(index>=count)return -1;int address=reg+index++;
   if(address==0x0B)return testWireStatus[bus];
   if(address==0x0C)return raw>>8;if(address==0x0D)return raw&255;return 0;
  }
};
using TestWire=TwoWire;
extern TwoWire Wire;
