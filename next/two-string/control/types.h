#pragma once
#include <array>
#include <cmath>
#include <cstdint>

namespace guitar::offline {
using TimeUs = std::uint64_t;
constexpr std::size_t Slide = 0, Press = 1, AxisCount = 2;
struct Generation {
  std::uint64_t boot = 0, reference = 0;
  bool valid() const { return boot != 0 && reference != 0; }
};
inline bool operator==(Generation a, Generation b) {
  return a.boot == b.boot && a.reference == b.reference;
}
inline bool operator!=(Generation a, Generation b) { return !(a == b); }
using References = std::array<Generation, AxisCount>;
inline bool valid(const References& r) { return r[0].valid() && r[1].valid(); }
inline double seconds(TimeUs elapsed) { return double(elapsed) / 1000000.0; }
inline bool nonnegative(double x) { return std::isfinite(x) && x >= 0; }
struct Observation {
  bool valid = false;
  Generation generation;
  TimeUs effective_us = 0, read_end_us = 0, time_uncertainty_us = 0;
  double position = 0, uncertainty = 0;
  std::uint64_t sequence = 0;
  bool uncertainty_bound_known = false;
};
}  // namespace guitar::offline
