#pragma once
#include "position_history.h"

namespace guitar::offline {
// Degree-five Bernstein position coefficients on normalized u in [0,1].
// Physical time is start_us + u * (end_us-start_us).
using Quintic = std::array<double, 6>;
struct KinematicState { double position = 0, velocity = 0, acceleration = 0; };
struct CurveBounds {
  double minimum_position = 0, maximum_position = 0;
  double maximum_velocity = 0, maximum_acceleration = 0, maximum_jerk = 0;
  KinematicState start, end;
  bool valid = false;
};
CurveBounds conservative_bounds(const Quintic& position, double duration_seconds);
double evaluate_position(const Quintic& position, double normalized_time);
struct AxisLimits {
  double minimum_position = 0, maximum_position = 0;
  double velocity = 0, acceleration = 0, jerk = 0;
  double trim_position = 0, trim_velocity = 0, trim_acceleration = 0, trim_jerk = 0;
  double tracking_error = 0, maximum_observation_uncertainty = 0;
};
struct SupervisorConfig {
  bool motion_permission_enabled = false;
  std::array<AxisLimits, AxisCount> axes;
  TimeUs maximum_sample_age_us = 0, maximum_sample_skew_us = 0;
  TimeUs maximum_clearance_age_us = 0;
  // theta_neutral(x) = -rope_degrees_per_mm*x. Units: slide mm, press degrees.
  double rope_degrees_per_mm = 0, coupled_residual_limit_degrees = 0;
  double released_path_envelope_degrees = 0;
  double boundary_position_tolerance = 0, boundary_velocity_tolerance = 0;
  double boundary_acceleration_tolerance = 0;
  double rest_velocity_tolerance = 0, rest_acceleration_tolerance = 0;
};
enum class FingerState { Unknown, Released, Pressed };
struct ClearanceEvidence {
  bool physically_verified = false;
  FingerState state = FingerState::Unknown;
  References references;
  TimeUs observed_us = 0, valid_until_us = 0;
};
struct CommitFrontier {
  References references;
  std::uint64_t plan_generation = 0;
  TimeUs immutable_until_us = 0;
  std::array<KinematicState, AxisCount> commanded_state;
};
struct CorrectionCandidate {
  References references;
  std::uint64_t plan_generation = 0;
  TimeUs start_us = 0, end_us = 0, preparation_deadline_us = 0, settle_reserve_us = 0;
  std::array<Quintic, AxisCount> nominal, commanded;
};
struct SettledEvidence {
  bool verified = false;
  References references;
  std::uint64_t plan_generation = 0;
  TimeUs evaluated_us = 0, since_us = 0;
  std::array<double, AxisCount> target_position{}, tolerance{};
  FingerState finger_state = FingerState::Unknown;
};
struct AttackRequest {
  bool armed = false;
  References references;
  std::uint64_t plan_generation = 0;
  TimeUs deadline_us = 0, minimum_settle_us = 0;
  std::array<double, AxisCount> target_position{}, tolerance{};
  FingerState required_finger_state = FingerState::Unknown;
  SettledEvidence settled;
};
struct SupervisorInput {
  TimeUs now_us = 0;
  References references;
  std::uint64_t plan_generation = 0;
  bool fault_latched = true;  // The owner must explicitly complete recovery.
  std::array<Observation, AxisCount> measured;
  std::array<HistoryEstimate, AxisCount> emitted_at_sample;
  double expected_depth_degrees = 0;
  ClearanceEvidence clearance;
  CommitFrontier frontier;
  const CorrectionCandidate* candidate = nullptr;
  AttackRequest attack;
};
enum class Disposition { Monitor, Hold, PermitCandidate, Fault };
enum class Reason {
  MonitoringOnly, NoCandidate, InvalidConfiguration, LatchedFault,
  ReferenceMismatch, PlanMismatch, InvalidSensor, StaleSensor, UncertaintyUnknown,
  MissingHistory, HistoryMismatch, TrackingError, CoupledResidual,
  ClearanceUnknown, FingerNotReleased, ImmutableQueue, FrontierGap,
  InvalidCandidate, BoundaryDiscontinuity, AxisLimit, TrimLimit,
  ClearancePath, CandidateNotAtRest, DeadlineExpired, DeadlineInfeasible,
  CandidateAccepted, ReadinessEvidenceMissing, CurrentPoseUncertain
};
struct Decision {
  Disposition disposition = Disposition::Monitor;
  Reason reason = Reason::MonitoringOnly;
  bool attack_ready = false;
};
Decision supervise(const SupervisorConfig& config, const SupervisorInput& input);
const char* reason_name(Reason reason);
}  // namespace guitar::offline
