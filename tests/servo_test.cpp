#include "Arduino.h"
#include "../firmware/guitar_robot/pick_servo.h"
#include <cassert>
#include <iostream>
uint64_t testUs=0;
uint32_t millis(){return uint32_t(testUs/1000);}
int main(){
  PickServo servo(26);assert(servo.begin());servo.configure(180);servo.setHome(80);servo.enable(true);
  uint32_t initial=testLedcDuty,writes=testLedcWrites;
  servo.moveFullSpeed(100);
  assert(servo.target()==100 && servo.current()==100 && testLedcDuty>initial && testLedcWrites==writes+1);
  assert(servo.isRunning());testUs=50000;servo.update();assert(servo.isRunning());
  testUs=120000;servo.update();assert(!servo.isRunning());
  servo.moveFullSpeed(80);assert(servo.isRunning());servo.stop();
  assert(!servo.enabled() && !servo.isRunning() && testLedcDuty==0);
  servo.enable(true);servo.moveTo(100,60);assert(servo.current()==80);
  testUs+=20000;servo.update();assert(servo.current()>80 && servo.current()<82);
  servo.stop();assert(servo.enabled() && !servo.isRunning() && testLedcDuty>0);
  testUs=(uint64_t(UINT32_MAX)-20)*1000;
  servo.moveFullSpeed(100);assert(servo.isRunning());testUs+=200000;servo.update();assert(!servo.isRunning());
  std::cout<<"PASS MG996R immediate PWM endpoint, glide compatibility, stop, and timer rollover\n";
}
