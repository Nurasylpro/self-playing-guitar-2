#pragma once
#include <stdint.h>
#include <math.h>
#include <algorithm>

namespace motion {
constexpr uint32_t TICK_US = 50;
constexpr float MAX_STEP_RATE = 200000;
constexpr int64_t ONE = int64_t(1) << 32;

// Integer quintic progress for the ISR: ESP32 interrupt handlers must not use the FPU.
inline __attribute__((always_inline)) int64_t progress(uint32_t tick, uint32_t total) {
  if (tick >= total || !total) return ONE;
  uint64_t u = (uint64_t(tick) << 32) / total;
  uint64_t u2 = (u * u) >> 32;
  uint64_t u3 = (u2 * u) >> 32;
  // s(u) <= 1, and each truncation lowers it, so this product fits uint64_t.
  uint64_t s = (u3 * (10 * uint64_t(ONE) - 15 * u + 6 * u2)) >> 32;
  return int64_t(s);
}

inline __attribute__((always_inline)) int32_t position(int32_t from, int32_t to, int64_t s) {
  int64_t d = int64_t(to) - from;
  int32_t done = int32_t(((d < 0 ? -d : d) * s + ONE / 2) >> 32);
  return from + (d < 0 ? -done : done);
}

inline float axisTime(float distance, float speed, float accel) {
  distance = fabsf(distance);
  if (distance == 0) return 0;
  // max s'(u) = 1.875, max |s''(u)| = 10/sqrt(3).
  return std::max(1.875f * distance / speed, sqrtf(5.773503f * distance / accel));
}

inline float duration(int32_t ds, int32_t dp, float slideStepsPerMm,
                      float pressStepsPerDeg, float slideSpeed, float pressSpeed,
                      float slideAccel, float pressAccel) {
  if (!ds && !dp) return 0;
  float t = std::max(axisTime(ds / slideStepsPerMm, slideSpeed, slideAccel),
                     axisTime(dp / pressStepsPerDeg, pressSpeed, pressAccel));
  t = std::max(t, 1.875f * std::max(fabsf(float(ds)), fabsf(float(dp))) / MAX_STEP_RATE);
  return std::max(0.03f, t);
}
}  // namespace motion
