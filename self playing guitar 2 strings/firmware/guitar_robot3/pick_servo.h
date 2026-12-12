// PickServo: the existing MG996R pick arm, on GPIO 26 (180-degree range configured by controller.cpp).
//
// Angles are the servo's own degrees, the same as servo_test: 0 = 500 us pulse, the middle (90 on a
// 180 deg servo) = 1500 us, 180 = 2500 us. You save two of them: position 1 (home, where the arm rests)
// and position 2. Every strum swings from one to the other.
//
// Plucks can send the saved endpoint immediately, using the MG996R's internal maximum-speed
// position controller. Manual jogging can still glide in small increments. PWM does not provide
// an independent acceleration command. update() maintains the glide and estimated busy time.
#pragma once
#include <Arduino.h>

class PickServo {
 public:
  explicit PickServo(uint8_t pin) : pin_(pin) {}

  bool begin() {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    ok_ = ledcAttach(pin_, 50, 16);   // 50 Hz, 16-bit duty: 0.3 us per count
#else
    ledcSetup(LEDC_CH, 50, 16);
    ledcAttachPin(pin_, LEDC_CH);
    ok_ = true;
#endif
    writeDuty(0);                     // no pulses until the pick is switched on
    return ok_;
  }

  // rangeDeg: the servo's full swing for 500..2500 us (270 or 180, on its label).
  void configure(float rangeDeg) { range_ = max(1.0f, rangeDeg); }

  // Where the arm is taken to be before the first move (position 1). The servo jumps there when it
  // switches on, because a servo cannot tell where it is.
  void setHome(float deg) { cur_ = target_ = clampDeg(deg); }

  // On: pulses hold the arm. Off: no pulses, the arm turns freely by hand.
  void enable(bool on) {
    on_ = on;
    fastMoving_ = false;
    cur_ = target_;
    if (on) writeAngle(cur_);
    else writeDuty(0);
  }

  // Glide to deg at degPerSec.
  void moveTo(float deg, float degPerSec) {
    fastMoving_ = false;
    target_ = clampDeg(deg);
    speed_ = max(1.0f, degPerSec);
    if (!on_) cur_ = target_;
  }

  void moveFullSpeed(float deg) {
    float next = clampDeg(deg), distance = fabsf(next - cur_);
    target_ = cur_ = next;
    fastMoving_ = on_ && distance > 0;
    fastEnd_ = millis() + (unsigned long)ceilf(fullSpeedTime(distance) * 1000);
    if (on_) writeAngle(next); // No software ramp: send the final saved pulse width now.
  }

  void stop() {
    target_ = cur_;
    // There is no servo angle feedback. During a direct swing, removing PWM is the
    // available stop action; do not claim that the commanded endpoint is measured position.
    if (fastMoving_) { on_ = false; fastMoving_ = false; writeDuty(0); }
  }

  void update() {
    if (fastMoving_) {
      if ((int32_t)(millis() - fastEnd_) >= 0) fastMoving_ = false;
      else return;
    }
    if (!on_ || millis() - last_ < 20) return;
    last_ = millis();
    if (cur_ == target_) return;
    float step = speed_ * 0.020f;
    if (fabsf(target_ - cur_) <= step) cur_ = target_;
    else cur_ += target_ > cur_ ? step : -step;
    writeAngle(cur_);
  }

  float target() const { return target_; }
  float current() const { return cur_; }
  float range() const { return range_; }
  bool isRunning() const { return on_ && (fastMoving_ || cur_ != target_); }
  bool enabled() const { return on_; }

  // TowerPro: 0.19 s/60 deg at 4.8 V, 0.15 s/60 deg at 6 V.
  // Use the slower rated value plus a PWM margin for scheduling, not a speed limiter.
  static float fullSpeedTime(float deg) { return fabsf(deg) > 0 ? fabsf(deg) * (0.19f / 60) + 0.04f : 0; }

  // Seconds a swing of "deg" takes at degPerSec, plus one pulse period (20 ms).
  static float swingTime(float deg, float degPerSec) { return fabsf(deg) / max(1.0f, degPerSec) + 0.02f; }

  // Pulse width (us) being sent now, 0 when off. For the state report and wiring checks.
  float pulseUs() const { return on_ ? usFor(cur_) : 0; }

 private:
  static const uint8_t LEDC_CH = 0;   // only used by Arduino-ESP32 2.x
  uint8_t pin_;
  bool ok_ = false, on_ = false, fastMoving_ = false;
  float range_ = 270, speed_ = 60;
  float target_ = 135, cur_ = 135;
  unsigned long last_ = 0, fastEnd_ = 0;

  float clampDeg(float d) const { return constrain(d, 0.0f, range_); }
  float usFor(float deg) const { return 500.0f + deg * 2000.0f / range_; }
  void writeAngle(float deg) { writeDuty((uint32_t)(usFor(deg) * 65536.0f / 20000.0f)); }
  void writeDuty(uint32_t duty) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    ledcWrite(pin_, duty);
#else
    ledcWrite(LEDC_CH, duty);
#endif
  }
};
