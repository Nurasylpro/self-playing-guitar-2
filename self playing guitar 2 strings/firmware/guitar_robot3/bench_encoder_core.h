#pragma once
#include <cmath>
#include <cstdint>
#include <limits>

// Diagnostic shaft tracking. This module never emits motor commands.
namespace benchenc {
using TimeUs = std::uint64_t;
constexpr double kCountDeg = 360.0 / 4096.0;
inline double unknown() { return std::numeric_limits<double>::quiet_NaN(); }
inline bool nonnegative(double v) { return std::isfinite(v) && v >= 0; }

struct RawReading {
  std::uint16_t raw = 0;
  std::uint8_t status = 0, transportCode = 0, attempts = 1;
  TimeUs beginUs = 0, endUs = 0;
  bool transportOk = false;
  bool magnetDetected() const { return (status & 0x20) != 0; }
  bool magnetTooWeak() const { return (status & 0x10) != 0; }
  bool magnetTooStrong() const { return (status & 0x08) != 0; }
  bool magnetOk() const { return magnetDetected() && !magnetTooWeak() && !magnetTooStrong(); }
};
struct Config {
  // These must bound physical motion, not just the currently requested command.
  double maximumVelocityDegS = 0, maximumAccelerationDegS2 = 0;
  double jumpAllowanceDeg = 3; // Jump detector allowance; NOT an accuracy claim.
  TimeUs maximumGapUs = 10000, maximumReadUs = 5000;
  int direction = 1; // multiplier converting raw sensor rotation to command sign
  double sensorErrorBoundDeg = unknown();
  double sensorLagBoundUs = unknown();
};
enum class Fault {
  None, Configuration, Transport, Magnet, RawRange, Timestamp,
  ReadTooLong, SampleGap, HalfTurnAmbiguous, ImplausibleIncrement, Stale
};
inline const char* faultName(Fault f) {
  switch (f) {
    case Fault::None:return "ok";case Fault::Configuration:return "configuration";
    case Fault::Transport:return "i2c";case Fault::Magnet:return "magnet";
    case Fault::RawRange:return "raw_range";case Fault::Timestamp:return "timestamp";
    case Fault::ReadTooLong:return "read_too_long";case Fault::SampleGap:return "sample_gap";
    case Fault::HalfTurnAmbiguous:return "half_turn_ambiguous";
    case Fault::ImplausibleIncrement:return "implausible_increment";
    case Fault::Stale:return "stale";
  }
  return "unknown";
}
struct RestError {
  bool valid = false, uncertaintyKnown = false;
  double measuredDeg = unknown(), commandedDeg = unknown(), errorDeg = unknown();
  double uncertaintyDeg = unknown();
};
struct State {
  RawReading reading;
  Fault fault = Fault::None;
  bool sampleValid = false, referenceValid = false, unwrapBoundCertified = false;
  std::uint64_t generation = 1, sequence = 0, goodSamples = 0, failures = 0;
  TimeUs nominalTimeUs = 0, maximumObservedGapUs = 0, maximumObservedReadUs = 0;
  double rawDeg = unknown(), totalRawDeg = unknown(), measuredDeg = unknown();
  // Isolated readings that disagreed with both neighbours (read glitches).
  std::uint64_t ignoredReadings = 0;
  // Last implausible jump seen (ignored or fatal), for the fault message.
  double lastJumpDeg = unknown(), lastJumpLimitDeg = unknown();
  std::uint16_t lastJumpFromRaw = 0, lastJumpToRaw = 0;
  TimeUs lastJumpGapUs = 0;
};

class Tracker {
 public:
  explicit Tracker(Config config) : config_(config) {}
  const State& state() const { return state_; }
  const Config& config() const { return config_; }
  bool referenceValid() const { return state_.referenceValid; }
  bool healthy(TimeUs now) const {
    return state_.sampleValid && now >= state_.reading.endUs &&
        now - state_.reading.endUs <= config_.maximumGapUs;
  }
  // A coordinate or direction change invalidates old references; no silent zeroing.
  bool configure(Config config) {
    invalidate(); config_ = config; return configurationValid();
  }
  // Updating the motion envelope does not change angle, direction or zero.
  bool updateMotionLimits(double velocity,double acceleration) {
    if(!std::isfinite(velocity)||velocity<=0||!nonnegative(acceleration))return false;
    config_.maximumVelocityDegS=velocity;config_.maximumAccelerationDegS2=acceleration;return true;
  }
  void invalidate() {
    if (state_.generation != std::numeric_limits<std::uint64_t>::max()) ++state_.generation;
    else exhausted_ = true;
    haveSample_ = false; pendingOutlier_ = false; state_.sampleValid = state_.referenceValid = false;
    state_.rawDeg = state_.totalRawDeg = state_.measuredDeg = unknown();
    zeroRawDeg_ = referenceCommandDeg_ = 0;
    referenceSensorBound_ = referenceProcedureBound_ = referenceLagBound_ = unknown();
  }
  // atRest: the caller guarantees no motor command since the previous accepted
  // sample. A held shaft cannot unwrap ambiguously during a brief CPU stall
  // (for example a flash save), so a long gap is then checked against the
  // jump allowance alone instead of invalidating the reference.
  bool update(const RawReading& reading, TimeUs now, bool atRest = false) {
    const TimeUs previousTime = state_.nominalTimeUs;
    const RawReading previousReading = state_.reading;
    const TimeUs previousDuration = previousReading.endUs >= previousReading.beginUs
        ? previousReading.endUs - previousReading.beginUs : 0;
    state_.reading = reading; ++state_.sequence;
    if (!configurationValid()) return reject(Fault::Configuration);
    if (!reading.transportOk) return reject(Fault::Transport);
    if (!reading.magnetOk()) return reject(Fault::Magnet);
    if (reading.raw >= 4096) return reject(Fault::RawRange);
    if (reading.beginUs > reading.endUs || reading.endUs > now)
      return reject(Fault::Timestamp);
    const TimeUs duration = reading.endUs - reading.beginUs;
    if (duration > state_.maximumObservedReadUs) state_.maximumObservedReadUs = duration;
    if (duration > config_.maximumReadUs) return reject(Fault::ReadTooLong);
    if (now - reading.endUs > config_.maximumGapUs) return reject(Fault::Stale);
    const TimeUs nominal = reading.beginUs + duration / 2;
    // This is a transaction midpoint, NOT a calibrated physical sensor timestamp.
    state_.unwrapBoundCertified = nonnegative(config_.sensorLagBoundUs) &&
        nonnegative(config_.sensorErrorBoundDeg);
    if (haveSample_) {
      if (nominal <= previousTime) return reject(Fault::Timestamp);
      const TimeUs gap = nominal - previousTime;
      if (gap > state_.maximumObservedGapUs) state_.maximumObservedGapUs = gap;
      const bool stalledAtRest = atRest && gap > config_.maximumGapUs;
      if (gap > config_.maximumGapUs && !stalledAtRest) return reject(Fault::SampleGap);
      // Include read apertures and, only when known, both internal lag bounds.
      double dt = (double(gap) + double(duration) / 2 + double(previousDuration) / 2) * 1e-6;
      if (nonnegative(config_.sensorLagBoundUs)) dt += 2 * config_.sensorLagBoundUs * 1e-6;
      double margin = config_.jumpAllowanceDeg + kCountDeg;
      if (nonnegative(config_.sensorErrorBoundDeg)) margin += 2 * config_.sensorErrorBoundDeg;
      const double bound = stalledAtRest ? margin : config_.maximumVelocityDegS * dt +
          0.5 * config_.maximumAccelerationDegS2 * dt * dt + margin;
      if (!std::isfinite(bound) || bound >= 180) return reject(Fault::HalfTurnAmbiguous);
      int delta = int(reading.raw) - int(lastRaw_);
      const bool halfTurn = delta == 2048 || delta == -2048;
      if (delta > 2048) delta -= 4096;
      if (delta < -2048) delta += 4096;
      if (halfTurn || std::abs(double(delta) * kCountDeg) > bound) {
        state_.lastJumpDeg = halfTurn ? 180.0 : double(delta) * kCountDeg;
        state_.lastJumpLimitDeg = bound; state_.lastJumpGapUs = gap;
        state_.lastJumpFromRaw = lastRaw_; state_.lastJumpToRaw = reading.raw;
        if (!pendingOutlier_) {
          // A single reading that disagrees with the last good one may be a
          // corrupted transfer. Keep the last accepted sample; the next
          // reading decides. Two in a row is treated as real motion.
          pendingOutlier_ = true; ++state_.ignoredReadings;
          state_.reading = previousReading; return true;
        }
        return reject(halfTurn ? Fault::HalfTurnAmbiguous : Fault::ImplausibleIncrement);
      }
      pendingOutlier_ = false;
      state_.totalRawDeg += double(delta) * kCountDeg;
    } else {
      state_.totalRawDeg = double(reading.raw) * kCountDeg;
    }
    if (!std::isfinite(state_.totalRawDeg)) return reject(Fault::ImplausibleIncrement);
    state_.rawDeg = double(reading.raw) * kCountDeg;
    state_.nominalTimeUs = nominal; state_.sampleValid = haveSample_ = true;
    lastRaw_ = reading.raw; state_.fault = Fault::None; ++state_.goodSamples;
    refreshMeasured(); return true;
  }
  // Call only after a physical Home/Neutral procedure and a completed, settled
  // command stream. This establishes an OPERATIONAL reference, not shaft accuracy.
  bool establishReference(double commandedDeg, TimeUs now, bool confirmedStopped,
                          double physicalReferenceBoundDeg = unknown()) {
    if (!confirmedStopped || !healthy(now) || !std::isfinite(commandedDeg)) return false;
    if (state_.generation == std::numeric_limits<std::uint64_t>::max()) return false;
    ++state_.generation;
    zeroRawDeg_ = state_.totalRawDeg; referenceCommandDeg_ = commandedDeg;
    referenceSensorBound_ = nonnegative(config_.sensorErrorBoundDeg)
        ? config_.sensorErrorBoundDeg + kCountDeg / 2 : unknown();
    referenceLagBound_ = config_.sensorLagBoundUs;
    referenceProcedureBound_ = physicalReferenceBoundDeg;
    state_.referenceValid = true; refreshMeasured(); return true;
  }
  // The owner supplies the timestamp when actual emitted motion ended, not when
  // the move was enqueued. CommandedDeg must use the same reference coordinate.
  RestError errorAtRest(double commandedDeg, TimeUs stoppedSinceUs, TimeUs now,
                        TimeUs settleUs, bool emittedStreamStopped) const {
    RestError r;
    if (!emittedStreamStopped || !state_.referenceValid || !healthy(now) ||
        !std::isfinite(commandedDeg) || stoppedSinceUs > state_.reading.beginUs ||
        state_.reading.beginUs - stoppedSinceUs < settleUs) return r;
    // When the lag bound is known, ensure the complete possible measurement
    // interval follows stop+settle. Unknown lag stays explicitly unqualified.
    if (nonnegative(config_.sensorLagBoundUs) &&
        double(state_.reading.beginUs - stoppedSinceUs - settleUs) < config_.sensorLagBoundUs)
      return r;
    r.valid = true; r.measuredDeg = state_.measuredDeg; r.commandedDeg = commandedDeg;
    r.errorDeg = commandedDeg - r.measuredDeg;
    r.uncertaintyKnown = nonnegative(config_.sensorErrorBoundDeg) &&
        nonnegative(referenceSensorBound_) && nonnegative(referenceProcedureBound_) &&
        nonnegative(config_.sensorLagBoundUs) && nonnegative(referenceLagBound_);
    if (r.uncertaintyKnown) r.uncertaintyDeg = config_.sensorErrorBoundDeg + kCountDeg / 2 +
        referenceSensorBound_ + referenceProcedureBound_;
    return r;
  }
 private:
  Config config_; State state_;
  bool haveSample_ = false, exhausted_ = false, pendingOutlier_ = false;
  std::uint16_t lastRaw_ = 0;
  double zeroRawDeg_ = 0, referenceCommandDeg_ = 0;
  double referenceSensorBound_ = unknown(), referenceProcedureBound_ = unknown();
  double referenceLagBound_ = unknown();
  bool configurationValid() const {
    return !exhausted_ && std::isfinite(config_.maximumVelocityDegS) &&
        config_.maximumVelocityDegS > 0 && nonnegative(config_.maximumAccelerationDegS2) &&
        nonnegative(config_.jumpAllowanceDeg) && config_.jumpAllowanceDeg < 180 &&
        config_.maximumGapUs > 0 && config_.maximumReadUs > 0 &&
        (config_.direction == 1 || config_.direction == -1) &&
        (std::isnan(config_.sensorErrorBoundDeg) || nonnegative(config_.sensorErrorBoundDeg)) &&
        (std::isnan(config_.sensorLagBoundUs) || nonnegative(config_.sensorLagBoundUs));
  }
  void refreshMeasured() {
    state_.measuredDeg = state_.referenceValid ? referenceCommandDeg_ +
        config_.direction * (state_.totalRawDeg - zeroRawDeg_) : unknown();
  }
  bool reject(Fault reason) {
    invalidate(); state_.fault = reason; ++state_.failures; return false;
  }
};
} // namespace benchenc
