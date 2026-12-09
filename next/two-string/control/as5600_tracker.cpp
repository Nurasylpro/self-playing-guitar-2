#include "as5600_tracker.h"
#include <limits>

namespace guitar::offline {
As5600Tracker::As5600Tracker(TrackerConfig c, std::uint64_t boot) : config_(c) {
  observation_.generation = {boot, 1};
  configuration_valid_ = boot != 0 && std::isfinite(c.units_per_revolution) &&
      c.units_per_revolution > 0 && std::isfinite(c.maximum_velocity) &&
      c.maximum_velocity > 0 && nonnegative(c.maximum_acceleration) &&
      nonnegative(c.sensor_uncertainty) && c.maximum_sample_age_us > 0;
}
void As5600Tracker::invalidate_reference() {
  if (have_raw_ || referenced_) {
    auto& revision = observation_.generation.reference;
    if (revision == std::numeric_limits<std::uint64_t>::max()) {
      configuration_valid_ = false;
      observation_.generation = {};
    } else ++revision;
  }
  have_raw_ = referenced_ = observation_.valid = false;
  reference_reading_uncertainty_ = reference_procedure_uncertainty_ = 0;
  observation_.uncertainty_bound_known = false;
}
TrackerStatus As5600Tracker::reject(TrackerStatus reason) {
  invalidate_reference();
  return reason;
}
TrackerStatus As5600Tracker::update(const RawSample& s, TimeUs now) {
  if (!configuration_valid_) return reject(TrackerStatus::InvalidConfiguration);
  if (!config_.sensor_uncertainty_known || !s.timing_uncertainty_known)
    return reject(TrackerStatus::UncertaintyUnknown);
  if (!s.transport_ok) return reject(TrackerStatus::TransportFailure);
  if (!s.magnet_detected || s.magnet_too_weak || s.magnet_too_strong)
    return reject(TrackerStatus::MagnetInvalid);
  if (s.angle >= 4096) return reject(TrackerStatus::InvalidRawAngle);
  if (s.begin_us > s.end_us || s.end_us > now || s.effective_us > s.end_us ||
      now - s.effective_us > config_.maximum_sample_age_us ||
      (have_raw_ && s.effective_us <= observation_.effective_us))
    return reject(TrackerStatus::InvalidTimestamp);
  const double count = config_.units_per_revolution / 4096.0;
  if (have_raw_) {
    const double dt = seconds(s.effective_us - observation_.effective_us);
    const double timing = seconds(s.time_uncertainty_us) +
                          seconds(observation_.time_uncertainty_us);
    const double bound_dt = dt + timing;
    const double bound = config_.maximum_velocity * bound_dt +
        0.5 * config_.maximum_acceleration * bound_dt * bound_dt +
        2 * config_.sensor_uncertainty + count;
    if (!std::isfinite(bound) || bound >= config_.units_per_revolution / 2)
      return reject(TrackerStatus::AliasingRisk);
    int delta = int(s.angle) - int(last_raw_);
    if (delta > 2048) delta -= 4096;
    if (delta < -2048) delta += 4096;
    if (std::abs(delta * count) > bound)
      return reject(TrackerStatus::ImplausibleMotion);
    unwrapped_ += delta * count;
  } else unwrapped_ = s.angle * count;
  if (!std::isfinite(unwrapped_)) return reject(TrackerStatus::ImplausibleMotion);
  have_raw_ = true;
  last_raw_ = s.angle;
  observation_.effective_us = s.effective_us;
  observation_.read_end_us = s.end_us;
  observation_.time_uncertainty_us = s.time_uncertainty_us;
  observation_.position = unwrapped_ - zero_;
  observation_.uncertainty = config_.sensor_uncertainty + 0.5 * count;
  if (referenced_) observation_.uncertainty +=
      reference_reading_uncertainty_ + reference_procedure_uncertainty_;
  if (!nonnegative(observation_.uncertainty)) return reject(TrackerStatus::UncertaintyUnknown);
  ++observation_.sequence;
  observation_.valid = referenced_;
  observation_.uncertainty_bound_known = true;
  return referenced_ ? TrackerStatus::Accepted : TrackerStatus::Unreferenced;
}
bool As5600Tracker::establish_reference(double position, TimeUs now, bool verified,
                                      double physical_uncertainty) {
  if (!configuration_valid_ || !verified || !have_raw_ || !std::isfinite(position) ||
      !nonnegative(physical_uncertainty) ||
      now < observation_.read_end_us || now < observation_.effective_us ||
      now - observation_.effective_us > config_.maximum_sample_age_us ||
      observation_.time_uncertainty_us > config_.maximum_sample_age_us-(now-observation_.effective_us))
    return false;
  const double single_reading = config_.sensor_uncertainty +
      0.5 * config_.units_per_revolution / 4096.0;
  // The captured zero is another uncertain reading. Its timestamp uncertainty
  // remains part of the reference even after newer samples have fresh timestamps.
  const double zero_reading = single_reading + config_.maximum_velocity *
      seconds(observation_.time_uncertainty_us);
  if (!nonnegative(single_reading + zero_reading + physical_uncertainty)) return false;
  if (observation_.generation.reference == std::numeric_limits<std::uint64_t>::max()) {
    invalidate_reference();
    return false;
  }
  ++observation_.generation.reference;
  zero_ = unwrapped_ - position;
  reference_reading_uncertainty_ = zero_reading;
  reference_procedure_uncertainty_ = physical_uncertainty;
  referenced_ = observation_.valid = true;
  observation_.position = position;
  // At the captured sample itself, subtraction of that same reading cancels its
  // sensor error. Only the certified physical reference position remains uncertain.
  observation_.uncertainty = physical_uncertainty;
  return true;
}
}  // namespace guitar::offline
