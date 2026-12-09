#pragma once
#include "types.h"
#include <limits>

namespace guitar::offline {
struct TrackerConfig {
  double units_per_revolution = 0;
  double maximum_velocity = 0, maximum_acceleration = 0;
  double sensor_uncertainty = 0;
  TimeUs maximum_sample_age_us = 0;
  bool sensor_uncertainty_known = false;
};
struct RawSample {
  std::uint16_t angle = 0;
  bool transport_ok = false, magnet_detected = false;
  bool magnet_too_weak = false, magnet_too_strong = false;
  TimeUs begin_us = 0, end_us = 0, effective_us = 0, time_uncertainty_us = 0;
  bool timing_uncertainty_known = false;
};
enum class TrackerStatus {
  Unreferenced, Accepted, InvalidConfiguration, TransportFailure,
  MagnetInvalid, InvalidTimestamp, InvalidRawAngle, AliasingRisk,
  ImplausibleMotion, UncertaintyUnknown
};
class As5600Tracker {
 public:
  As5600Tracker(TrackerConfig config, std::uint64_t unique_boot_id);
  TrackerStatus update(const RawSample& sample, TimeUs now_us);
  // The physical position bound must apply at the captured sample's effective
  // time/uncertainty interval (or the mechanism must be held through it).
  // now_us only checks freshness; it does not retime the captured reference.
  bool establish_reference(double position, TimeUs now_us,
                           bool physical_procedure_verified = false,
                           double physical_reference_uncertainty =
                               std::numeric_limits<double>::quiet_NaN());
  void invalidate_reference();
  const Observation& observation() const { return observation_; }
  Generation generation() const { return observation_.generation; }
 private:
  TrackerConfig config_;
  bool configuration_valid_ = false, have_raw_ = false, referenced_ = false;
  std::uint16_t last_raw_ = 0;
  double unwrapped_ = 0, zero_ = 0;
  double reference_reading_uncertainty_ = 0, reference_procedure_uncertainty_ = 0;
  Observation observation_;
  TrackerStatus reject(TrackerStatus reason);
};
}  // namespace guitar::offline
