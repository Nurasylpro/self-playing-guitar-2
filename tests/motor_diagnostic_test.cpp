#include "Arduino.h"
#include "Wire.h"
#include <cassert>
#include <iostream>
#include "../firmware/motor_diagnostic/motor_diagnostic.ino"
TestSerial Serial;TestWire Wire;
uint64_t testUs=0;void (*testTimer)()=nullptr;
bool testEncoderOnline=true,autoPing=true,slipDone=false,injectStop=false;
int pins[40]={},physicalSlide=1000,physicalPress=0;
bool skipSlide=false,skipPress=false,hwSlideReverse=false,hwPressReverse=false,openSwitch=false;
uint32_t millis(){return testUs/1000;}
uint32_t micros(){return testUs;}
void pinMode(int,int){}
int digitalRead(int pin){return pin==13?(openSwitch||physicalSlide>0?HIGH:LOW):pins[pin];}
void digitalWrite(int pin,int value){
  bool rise=value==HIGH&&pins[pin]==LOW;pins[pin]=value;
  if(!rise)return;
  if(pin==32&&pins[14]==LOW){physicalSlide+=(pins[33]==LOW?1:-1)*(hwSlideReverse?-1:1);if(skipSlide&&!slipDone&&physicalSlide>1800){physicalSlide-=40;slipDone=true;}}
  if(pin==18&&pins[23]==LOW){physicalPress+=(pins[19]==HIGH?1:-1)*(hwPressReverse?-1:1);if(skipPress&&!slipDone&&physicalPress>180){physicalPress-=30;slipDone=true;}}
}
float testEncoderAngle(){return 100+physicalPress*360.0f/1600;}
void delayMicroseconds(uint32_t){}
void delay(uint32_t ms){
  for(uint32_t i=0;i<ms*20;i++){
    testUs+=50;if(testTimer)testTimer();
    if(autoPing&&testUs%700000==0)for(char c:std::string("PING\n"))Serial.input.push_back(c);
    if(injectStop&&testUs>1000000){for(char c:std::string("STOP\n"))Serial.input.push_back(c);injectStop=false;}
  }
}
int main(int argc,char**argv){
  assert(argc==2);std::string scenario=argv[1];setup();
  command("CONFIG 80 1600 1600 330 0 0 80 0.4 3.6");assert(configured);
  if(scenario=="config"){
    configured=false;command("CONFIG nan 1600 1600 330 0 0 80 0.4 3.6");assert(aborted&&!configured);
  }else if(scenario=="protocol"){
    Serial.output.clear();for(char c:std::string("PING\n"))Serial.input.push_back(c);loop();assert(Serial.output.empty());
    for(char c:std::string("HELLO\n")){Serial.input.push_back(c);}
    loop();assert(Serial.output.find("guitar-motor-diagnostic")!=std::string::npos);assert(Serial.output.find("\"event\":\"done\"")!=std::string::npos);
  }else if(scenario=="press"||scenario=="press_skip"||scenario=="encoder"||scenario=="press_reverse"||scenario=="press_long"){
    skipPress=scenario=="press_skip";
    if(scenario=="encoder")testEncoderOnline=false;
    if(scenario=="press_reverse"){hwPressReverse=true;command("CONFIG 80 1600 1600 330 0 1 80 0.4 3.6");}
    command(scenario=="press_long"?"PRESS 1000 10000 1450 3":"PRESS 1000 10000 90 3");
    if(scenario=="press"||scenario=="press_reverse"||scenario=="press_long"){assert(!aborted);assert(Serial.output.find("\"pass\":true")!=std::string::npos);assert(abs(physicalPress)<2);assert(pins[23]==LOW);}
    else assert(aborted);
  }else if(scenario=="watchdog"){
    autoPing=false;command("HOME");assert(aborted);assert(Serial.output.find("heartbeat lost")!=std::string::npos);
  }else if(scenario=="stop"){
    injectStop=true;command("HOME");assert(aborted);assert(Serial.output.find("operator stop")!=std::string::npos);
  }else if(scenario=="switch"){
    openSwitch=true;command("HOME");assert(aborted);assert(Serial.output.find("did not change")!=std::string::npos);
  }else{
    if(scenario=="slide_tolerant"){
      command("TOL 10 3.6");assert(!aborted&&slideTol==10&&!homed);
    }
    if(scenario=="slide_reverse"){hwSlideReverse=true;command("CONFIG 80 1600 1600 330 1 0 80 0.4 3.6");}
    command("HOME");assert(homed&&!aborted);
    skipSlide=scenario=="slide_skip"||scenario=="slide_tolerant";Serial.output.clear();
    command("SLIDE 300 3000 300 4");
    if(scenario=="slide_skip"){assert(aborted);assert(Serial.output.find("\"pass\":false")!=std::string::npos);}
    else{assert(!aborted&&homed);assert(Serial.output.find("\"pass\":true")!=std::string::npos);assert(pins[14]==LOW);}
    if(scenario=="slide_tolerant"){
      auto at=Serial.output.find("\"returnErrorMm\":");assert(at!=std::string::npos);
      float measured=std::stof(Serial.output.substr(at+16));assert(fabsf(measured)>.4f&&fabsf(measured)<10);
    }
    assert(physicalPress==0);
  }
  assert(!pulses::snapshot().running);
  if(aborted)assert(pins[23]==HIGH&&pins[14]==HIGH);
  std::cout<<scenario<<" passed\n";
}
