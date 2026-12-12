#pragma once
#include "bench_encoder_core.h"
#include <cstddef>
#include <Wire.h>
#include <esp_timer.h>

namespace benchenc {
// One address 0x36 per bus. Does not burn OTP or modify sensor configuration.
class As5600Bus {
 public:
  explicit As5600Bus(TwoWire& wire) : wire_(wire) {}
  bool begin(int sda, int scl, std::uint32_t clockHz = 400000, std::uint16_t timeoutMs = 2) {
    const bool ok = wire_.begin(sda, scl, clockHz);
    wire_.setTimeOut(timeoutMs); return ok;
  }
  RawReading read() {
    RawReading first=readOnce();
    // A single fast transport glitch may be retried. Never retry magnet faults,
    // invent a sample, or hide the time spent in the failed transaction.
    if(first.transportOk||first.endUs-first.beginUs>2000)return first;
    RawReading second=readOnce();second.beginUs=first.beginUs;second.attempts=2;return second;
  }
 private:
  RawReading readOnce() {
    RawReading r; r.beginUs = static_cast<TimeUs>(esp_timer_get_time());
    wire_.beginTransmission(0x36);
    if (wire_.write(static_cast<std::uint8_t>(0x0B)) != 1) {
      r.transportCode = 0xFE; wire_.endTransmission(true);
    } else {
      r.transportCode = wire_.endTransmission(false);
      if (!r.transportCode) {
        const std::size_t count = wire_.requestFrom(static_cast<std::uint8_t>(0x36), std::size_t(3), true);
        if (count == 3 && wire_.available() >= 3) {
          const int status = wire_.read(), hi = wire_.read(), lo = wire_.read();
          if (status >= 0 && hi >= 0 && lo >= 0) {
            r.status = static_cast<std::uint8_t>(status);
            r.raw = static_cast<std::uint16_t>(((hi & 0x0F) << 8) | lo);
            r.transportOk = true;
          } else r.transportCode = 0xFC;
        } else r.transportCode = 0xFD;
      }
    }
    r.endUs = static_cast<TimeUs>(esp_timer_get_time()); return r;
  }
 private:
  TwoWire& wire_;
};
} // namespace benchenc
