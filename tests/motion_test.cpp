#include "../firmware/guitar_robot/motion_math.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>
int main() {
  assert(motion::progress(0, 1000) == 0);
  assert(motion::progress(1000, 1000) == motion::ONE);
  uint64_t samples = 0;
  for (int32_t distance : {1, 20, 2000, 6000, 20000, 512000, 153600000}) {
    float seconds = motion::duration(distance, distance, 20, 1600.0f / 360, 400, 3600, 20000, 100000);
    uint32_t ticks = uint32_t(ceilf(seconds * 20000));
    // All ticks for normal moves, deterministic samples for extreme legacy scales.
    uint32_t stride = std::max(1u, ticks / 200000);
    for (uint32_t t = 1; t < ticks; t += stride) {
      double u = double(t) / ticks;
      double exact = u*u*u*(10+u*(-15+6*u));
      assert(std::fabs(double(motion::progress(t,ticks))/motion::ONE-exact) < 5e-9);
      int32_t now=motion::position(0,distance,motion::progress(t,ticks));
      int32_t before=motion::position(0,distance,motion::progress(t-1,ticks));
      assert(now-before <= 1 && now-before >= -1);
      assert(motion::position(0,-distance,motion::progress(t,ticks)) == -now);
      ++samples;
    }
  }
  float spoolLimited=motion::duration(6000, -8988, 20, 1600.0f/360, 100, 90, 1000, 3600);
  assert(spoolLimited >= 1.875f * (8988 / (1600.0f/360)) / 90);
  assert(motion::axisTime(0,100,1000) == 0);
  std::cout << "PASS motion math (" << samples << " profile samples)\n";
}
