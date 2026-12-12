#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <string>
#include <deque>
#include <type_traits>
using std::isfinite;
using std::isnan;
using std::max;
using std::min;
#define PI 3.14159265358979323846
#define HIGH 1
#define LOW 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define ESP_ARDUINO_VERSION_MAJOR 3
#define ARDUINO_ISR_ATTR
#define portMUX_INITIALIZER_UNLOCKED 0
using portMUX_TYPE = int;
inline void portENTER_CRITICAL(portMUX_TYPE*) {}
inline void portEXIT_CRITICAL(portMUX_TYPE*) {}
inline void portENTER_CRITICAL_ISR(portMUX_TYPE*) {}
inline void portEXIT_CRITICAL_ISR(portMUX_TYPE*) {}
template<class T> T constrain(T x, T lo, T hi) { return std::min(std::max(x, lo), hi); }
class String {
  std::string data;
public:
  String() = default;
  String(const char* s): data(s ? s : "") {}
  String(std::string s): data(std::move(s)) {}
  template<class T, typename = std::enable_if_t<std::is_integral_v<T>>> String(T v): data(std::to_string(v)) {}
  String(float v, int places = 2) { char b[80]; std::snprintf(b, sizeof b, "%.*f", places, double(v)); data = b; }
  const char* c_str() const { return data.c_str(); }
  size_t length() const { return data.length(); }
  bool startsWith(const char* prefix) const { return data.rfind(prefix,0)==0; }
  bool operator==(const char* other) const { return data==other; }
  String& operator+=(char c) { data+=c;return *this; }
  String& operator+=(const String& b) { data += b.data; return *this; }
  friend String operator+(const String& a, const String& b) { return a.data + b.data; }
};
struct TestSerial {
  std::deque<char> input;
  std::string output;
  size_t txBufferSize=0;
  void setTxBufferSize(size_t value){txBufferSize=value;}
  void begin(int) {}
  int available() { return int(input.size()); }
  int availableForWrite() { return 4096; }
  size_t write(const uint8_t* bytes,size_t count) { output.append(reinterpret_cast<const char*>(bytes),count); return count; }
  char read() { char c = input.front(); input.pop_front(); return c; }
  void println(const String& s) { output += s.c_str(); output += '\n'; }
  void printf(const char* fmt, ...) {
    char b[8192]; va_list a; va_start(a, fmt); std::vsnprintf(b, sizeof b, fmt, a); va_end(a); output += b;
  }
};
extern TestSerial Serial;
extern uint64_t testUs;
uint32_t millis();
uint32_t micros();
void pinMode(int, int);
void digitalWrite(int, int);
int digitalRead(int);
void delayMicroseconds(uint32_t);
void delay(uint32_t);
struct hw_timer_t {};
extern void (*testTimer)();
inline hw_timer_t* timerBegin(uint32_t) { static hw_timer_t timer; return &timer; }
inline void timerAttachInterrupt(hw_timer_t*, void (*callback)()) { testTimer = callback; }
inline void timerAlarm(hw_timer_t*, uint64_t, bool, uint64_t) {}
inline bool ledcAttach(uint8_t, int, int) { return true; }
inline uint32_t testLedcDuty = 0, testLedcWrites = 0;
inline void ledcWrite(uint8_t, uint32_t duty) { testLedcDuty = duty; ++testLedcWrites; }
