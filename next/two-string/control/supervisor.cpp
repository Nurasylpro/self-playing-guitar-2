#include "supervisor.h"
#include <algorithm>
#include <limits>

namespace guitar::offline {
namespace {
template <std::size_t N> double max_abs(const std::array<double, N>& values) {
  double result = 0;
  for (double v : values) result = std::max(result, std::abs(v));
  return result;
}
template <std::size_t N> bool all_finite(const std::array<double, N>& values) {
  for (double v : values) if (!std::isfinite(v)) return false;
  return true;
}
template <std::size_t N>
std::array<double, N-1> derivative(const std::array<double, N>& p, double duration) {
  std::array<double, N-1> d{};
  for (std::size_t n = 0; n+1 < N; ++n) d[n] = (N-1) * (p[n+1]-p[n]) / duration;
  return d;
}
bool config_valid(const SupervisorConfig& c) {
  if (c.maximum_sample_age_us == 0 || c.maximum_clearance_age_us == 0 || !std::isfinite(c.rope_degrees_per_mm) ||
      c.rope_degrees_per_mm <= 0 || !nonnegative(c.coupled_residual_limit_degrees) ||
      !nonnegative(c.released_path_envelope_degrees) ||
      !nonnegative(c.boundary_position_tolerance) ||
      !nonnegative(c.boundary_velocity_tolerance) ||
      !nonnegative(c.boundary_acceleration_tolerance) ||
      !nonnegative(c.rest_velocity_tolerance) ||
      !nonnegative(c.rest_acceleration_tolerance)) return false;
  for (const auto& a : c.axes) {
    if (!std::isfinite(a.minimum_position) || !std::isfinite(a.maximum_position) ||
        a.maximum_position <= a.minimum_position || !std::isfinite(a.velocity) ||
        a.velocity <= 0 || !std::isfinite(a.acceleration) || a.acceleration <= 0 ||
        !std::isfinite(a.jerk) || a.jerk <= 0 || !nonnegative(a.trim_position) ||
        !nonnegative(a.trim_velocity) || !nonnegative(a.trim_acceleration) ||
        !nonnegative(a.trim_jerk) || !nonnegative(a.tracking_error) ||
        !nonnegative(a.maximum_observation_uncertainty)) return false;
  }
  return true;
}
bool near(double a, double b, double tolerance) {
  return std::isfinite(a) && std::isfinite(b) && std::abs(a-b) <= tolerance;
}
Decision fault(Reason reason) { return {Disposition::Fault, reason, false}; }
Decision hold(Reason reason) { return {Disposition::Hold, reason, false}; }
bool clearance_current(const SupervisorConfig& c, const SupervisorInput& in, TimeUs through) {
  const auto& e = in.clearance;
  return e.physically_verified && e.state != FingerState::Unknown &&
      e.references == in.references && e.observed_us <= in.now_us &&
      in.now_us-e.observed_us <= c.maximum_clearance_age_us &&
      e.valid_until_us >= through;
}
}  // namespace

double evaluate_position(const Quintic& p, double u) {
  if (!all_finite(p) || !std::isfinite(u) || u < 0 || u > 1)
    return std::numeric_limits<double>::quiet_NaN();
  auto work = p;
  for (std::size_t n = work.size()-1; n > 0; --n)
    for (std::size_t i = 0; i < n; ++i) work[i] = (1-u)*work[i] + u*work[i+1];
  return work[0];
}
CurveBounds conservative_bounds(const Quintic& p, double duration) {
  CurveBounds b;
  if (!all_finite(p) || !std::isfinite(duration) || duration <= 0) return b;
  const auto v = derivative(p, duration);
  const auto a = derivative(v, duration);
  const auto j = derivative(a, duration);
  if (!all_finite(v) || !all_finite(a) || !all_finite(j)) return b;
  b.minimum_position = *std::min_element(p.begin(), p.end());
  b.maximum_position = *std::max_element(p.begin(), p.end());
  b.maximum_velocity = max_abs(v); b.maximum_acceleration = max_abs(a);
  b.maximum_jerk = max_abs(j);
  b.start = {p.front(), v.front(), a.front()};
  b.end = {p.back(), v.back(), a.back()};
  b.valid = true;
  return b;
}
Decision supervise(const SupervisorConfig& c, const SupervisorInput& in) {
  if (!c.motion_permission_enabled) return {};
  if (!config_valid(c)) return fault(Reason::InvalidConfiguration);
  if (in.fault_latched) return fault(Reason::LatchedFault);
  if (!valid(in.references) || in.frontier.references != in.references)
    return fault(Reason::ReferenceMismatch);
  if (in.plan_generation == 0 || in.frontier.plan_generation != in.plan_generation)
    return fault(Reason::PlanMismatch);
  if (!std::isfinite(in.expected_depth_degrees)) return fault(Reason::InvalidSensor);
  if (in.attack.armed && in.attack.references != in.references)
    return fault(Reason::ReferenceMismatch);
  if (in.attack.armed && in.attack.plan_generation != in.plan_generation)
    return fault(Reason::PlanMismatch);
  if (in.attack.armed && in.now_us > in.attack.deadline_us)
    return fault(Reason::DeadlineExpired);
  std::array<double, AxisCount> uncertainty{};
  for (std::size_t i = 0; i < AxisCount; ++i) {
    const auto& m = in.measured[i]; const auto& h = in.emitted_at_sample[i];
    if (m.generation != in.references[i] || h.generation != in.references[i])
      return fault(Reason::ReferenceMismatch);
    if (!m.valid || !std::isfinite(m.position) || !nonnegative(m.uncertainty) ||
        m.read_end_us > in.now_us || m.effective_us > m.read_end_us)
      return fault(Reason::InvalidSensor);
    if (!m.uncertainty_bound_known) return hold(Reason::UncertaintyUnknown);
    if (in.now_us - m.effective_us > c.maximum_sample_age_us ||
        m.time_uncertainty_us > c.maximum_sample_age_us - (in.now_us-m.effective_us))
      return hold(Reason::StaleSensor);
    if (h.status != HistoryStatus::Ok) return hold(Reason::MissingHistory);
    if (h.time_us != m.effective_us || !std::isfinite(h.position) || !nonnegative(h.uncertainty))
      return fault(Reason::HistoryMismatch);
    uncertainty[i] = m.uncertainty + c.axes[i].velocity * seconds(m.time_uncertainty_us);
    if (!nonnegative(uncertainty[i]) || uncertainty[i] > c.axes[i].maximum_observation_uncertainty)
      return hold(Reason::StaleSensor);
    if (std::abs(h.position-m.position) + h.uncertainty + uncertainty[i] > c.axes[i].tracking_error)
      return fault(Reason::TrackingError);
  }
  const auto ts = in.measured[Slide].effective_us, tp = in.measured[Press].effective_us;
  const TimeUs skew = ts > tp ? ts-tp : tp-ts;
  if (skew > c.maximum_sample_skew_us) return hold(Reason::StaleSensor);
  const double skew_bound = ts < tp ? c.rope_degrees_per_mm*c.axes[Slide].velocity*seconds(skew)
                                    : c.axes[Press].velocity*seconds(skew);
  const double residual = in.measured[Press].position +
      c.rope_degrees_per_mm*in.measured[Slide].position - in.expected_depth_degrees;
  const double residual_bound = std::abs(residual) + uncertainty[Press] +
      c.rope_degrees_per_mm*uncertainty[Slide] + skew_bound;
  if (!std::isfinite(residual_bound) || residual_bound > c.coupled_residual_limit_degrees)
    return fault(Reason::CoupledResidual);
  if (!clearance_current(c, in, in.now_us)) return hold(Reason::ClearanceUnknown);
  if (in.clearance.state == FingerState::Released && in.expected_depth_degrees != 0)
    return hold(Reason::ClearanceUnknown);
  if (in.candidate) {
    const auto& p = *in.candidate;
    if (p.references != in.references) return fault(Reason::ReferenceMismatch);
    if (p.plan_generation != in.plan_generation) return fault(Reason::PlanMismatch);
    if (in.now_us > p.preparation_deadline_us) return fault(Reason::DeadlineExpired);
    if (p.end_us <= p.start_us || p.start_us < in.now_us)
      return hold(Reason::InvalidCandidate);
    if (p.start_us < in.frontier.immutable_until_us) return hold(Reason::ImmutableQueue);
    if (p.start_us != in.frontier.immutable_until_us) return hold(Reason::FrontierGap);
    if (in.clearance.state != FingerState::Released || in.expected_depth_degrees != 0)
      return hold(Reason::FingerNotReleased);
    if (!clearance_current(c, in, p.end_us)) return hold(Reason::ClearanceUnknown);
    const TimeUs deadline = in.attack.armed
        ? std::min(p.preparation_deadline_us, in.attack.deadline_us) : p.preparation_deadline_us;
    if (p.end_us > deadline || p.settle_reserve_us > deadline-p.end_us)
      return hold(Reason::DeadlineInfeasible);
    const double duration = seconds(p.end_us-p.start_us);
    for (std::size_t i = 0; i < AxisCount; ++i) {
      const auto total = conservative_bounds(p.commanded[i], duration);
      const auto nominal = conservative_bounds(p.nominal[i], duration);
      if (!total.valid || !nominal.valid) return hold(Reason::InvalidCandidate);
      const auto& f = in.frontier.commanded_state[i];
      if (!near(total.start.position, f.position, c.boundary_position_tolerance) ||
          !near(total.start.velocity, f.velocity, c.boundary_velocity_tolerance) ||
          !near(total.start.acceleration, f.acceleration, c.boundary_acceleration_tolerance))
        return hold(Reason::BoundaryDiscontinuity);
      const auto& limit = c.axes[i];
      if (total.minimum_position < limit.minimum_position || total.maximum_position > limit.maximum_position ||
          total.maximum_velocity > limit.velocity || total.maximum_acceleration > limit.acceleration ||
          total.maximum_jerk > limit.jerk) return hold(Reason::AxisLimit);
      Quintic difference{};
      for (std::size_t n = 0; n < difference.size(); ++n)
        difference[n] = p.commanded[i][n] - p.nominal[i][n];
      const auto trim = conservative_bounds(difference, duration);
      if (!trim.valid || std::max(std::abs(trim.minimum_position), std::abs(trim.maximum_position)) > limit.trim_position ||
          trim.maximum_velocity > limit.trim_velocity || trim.maximum_acceleration > limit.trim_acceleration ||
          trim.maximum_jerk > limit.trim_jerk) return hold(Reason::TrimLimit);
      if (std::abs(total.end.velocity) > c.rest_velocity_tolerance ||
          std::abs(total.end.acceleration) > c.rest_acceleration_tolerance)
        return hold(Reason::CandidateNotAtRest);
    }
    Quintic released_offset{};
    for (std::size_t n = 0; n < released_offset.size(); ++n)
      released_offset[n] = p.commanded[Press][n] + c.rope_degrees_per_mm*p.commanded[Slide][n];
    if (!all_finite(released_offset) || max_abs(released_offset) > c.released_path_envelope_degrees)
      return hold(Reason::ClearancePath);
    return {Disposition::PermitCandidate, Reason::CandidateAccepted, false};
  }
  Decision result{Disposition::Hold, Reason::NoCandidate, false};
  const auto& a = in.attack;
  if (!a.armed) return result;
  const auto& settled = a.settled;
  if (!settled.verified || settled.evaluated_us != in.now_us ||
      settled.references != in.references || settled.plan_generation != in.plan_generation ||
      a.required_finger_state == FingerState::Unknown ||
      a.required_finger_state != in.clearance.state || settled.finger_state != a.required_finger_state ||
      settled.since_us > in.now_us || in.now_us-settled.since_us < a.minimum_settle_us ||
      in.frontier.immutable_until_us != in.now_us)
    return hold(Reason::ReadinessEvidenceMissing);
  for (std::size_t i = 0; i < AxisCount; ++i) {
    if (!std::isfinite(a.target_position[i]) || !nonnegative(a.tolerance[i]) ||
        !near(settled.target_position[i], a.target_position[i], 0) ||
        !nonnegative(settled.tolerance[i]) || settled.tolerance[i] > a.tolerance[i])
      return hold(Reason::ReadinessEvidenceMissing);
    // Historical tracking uses the sample's own timestamp. Attack readiness needs
    // a bound on position NOW, including every possible motion since that sample.
    const double current_pose_uncertainty = uncertainty[i] +
        c.axes[i].velocity * seconds(in.now_us-in.measured[i].effective_us);
    if (!nonnegative(current_pose_uncertainty) ||
        std::abs(in.measured[i].position-a.target_position[i]) + current_pose_uncertainty > a.tolerance[i] ||
        !near(in.frontier.commanded_state[i].position, a.target_position[i], a.tolerance[i]) ||
        !near(in.frontier.commanded_state[i].velocity, 0, c.rest_velocity_tolerance) ||
        !near(in.frontier.commanded_state[i].acceleration, 0, c.rest_acceleration_tolerance))
      return hold(Reason::CurrentPoseUncertain);
  }
  result.attack_ready = true;
  return result;
}
const char* reason_name(Reason r) {
  switch (r) {
#define NAME(x) case Reason::x: return #x
    NAME(MonitoringOnly); NAME(NoCandidate); NAME(InvalidConfiguration); NAME(LatchedFault);
    NAME(ReferenceMismatch); NAME(PlanMismatch); NAME(InvalidSensor); NAME(StaleSensor); NAME(UncertaintyUnknown);
    NAME(MissingHistory); NAME(HistoryMismatch); NAME(TrackingError); NAME(CoupledResidual);
    NAME(ClearanceUnknown); NAME(FingerNotReleased); NAME(ImmutableQueue); NAME(FrontierGap);
    NAME(InvalidCandidate); NAME(BoundaryDiscontinuity); NAME(AxisLimit); NAME(TrimLimit);
    NAME(ClearancePath); NAME(CandidateNotAtRest); NAME(DeadlineExpired); NAME(DeadlineInfeasible);
    NAME(CandidateAccepted); NAME(ReadinessEvidenceMissing); NAME(CurrentPoseUncertain);
#undef NAME
  }
  return "Unknown";
}
}  // namespace guitar::offline
