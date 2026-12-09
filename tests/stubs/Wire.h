#pragma once
#include "Arduino.h"
extern bool testEncoderOnline;
float testEncoderAngle();
struct TestWire {
  int index = 0, raw = 0, reg = 0;
  void begin(int, int) {}
  void setClock(int) {}
  void setTimeOut(int) {}
  void beginTransmission(int) {}
  void write(int value) { reg=value; }
  int endTransmission(bool) { return testEncoderOnline ? 0 : 1; }
  size_t requestFrom(uint8_t, size_t n) {
    float a = std::fmod(testEncoderAngle(), 360.0f); if (a < 0) a += 360;
    raw = int(a * 4096.0f / 360.0f) & 4095; index = 0; return n;
  }
  int read() { if(reg==0x0B)return 0x20;return index++ ? raw & 255 : raw >> 8; }
};
extern TestWire Wire;
