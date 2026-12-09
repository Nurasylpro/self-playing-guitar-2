# Offline encoder feedback reference foundation

This is portable C++17 with no dependencies beyond the standard library. It has no GPIO, serial, I2C, motor-driver, picker, or ESP32 adapter and cannot drive the guitar. It is a timestamp tracker, emitted-command history, and correction-candidate validator. It is **not a complete closed-loop controller**: it contains no candidate generator, PID, estimator tuning, score scheduler, physical plant model, or validated hardware profile.

The source is isolated from the existing firmware and the website prototype. Nothing was flashed or deployed.

## Run the deterministic tests

From PowerShell, run this exact command (the script works from any current directory):

```powershell
& 'C:\Users\nuamy\Documents\Codex\2026-12-01\i-want-you-to-write-code\work\two-string\control\test.ps1'
```

The default compiler is `C:\msys64\ucrt64\bin\g++.exe`. An alternative compatible compiler can be supplied with `-Compiler`. The script compiles with `-std=c++17 -Wall -Wextra -Wpedantic -Werror -O2 -static-libgcc -static-libstdc++`, writes `.build/control_tests.exe`, then runs it. A compile or test failure fails the script. Build products are ignored; omit `.build` and executables from distributed source packages.

## Modules and units

| Module | Contract |
| --- | --- |
| `as5600_tracker.h/.cpp` | Validate raw 0..4095 angle/status and timestamps, unwrap only inside a conservative half-turn bound, require an explicit verified reference procedure, and carry a unique boot/reference generation. |
| `position_history.h/.cpp` | Record **already emitted** positions; query the same physical coordinate and generation at an encoder sample's effective time. No extrapolation, future records, duplicate timestamps, excessive interpolation gaps, or uncertified interpolation. |
| `supervisor.h/.cpp` | Compare time-aligned measured/emitted positions, check coupled geometry and clear-state evidence, and validate externally generated total-command and nominal quintic curves. Return a decision; never emit motion. |

Times use unsigned 64-bit microseconds on one monotonically increasing local clock. A per-node adapter must convert synchronized musical deadlines into that clock with a separately bounded synchronization error. Do not pass a wrapping `millis()` value or mix clock epochs. Position units are slider mm and press-shaft degrees; velocities, accelerations, and jerk use seconds. A slider encoder uses `units_per_revolution=80` only when the actual mechanics establish 80 mm/rev; a press encoder uses 360. These are shaft-to-position conversions, not direct carriage/rope measurements.

`Generation {boot, reference}` must be nonzero and never reused for a different physical reference. The owner supplies a genuinely new boot identifier; a hardcoded boot ID is not sufficient after reset. The two axes have independent reference tokens. Rehoming/re-neutralizing changes a token and requires resetting that axis's emitted history and rebuilding the frontier, clearance/settle evidence, attacks, and correction candidates. A separate nonzero `plan_generation` invalidates canceled musical plans. The supervisor does not create epochs or synchronize nodes.

## Sensor uncertainty and wrapping

The tracker receives host read start/end times, an **estimated** effective measurement time, and an explicit time-uncertainty bound. It does not assume the read midpoint is the actual AS5600 sample instant. Sensor internal updates, filter dynamics, I2C transfer, scheduling jitter, and timestamp calibration must be included by a future adapter. `timing_uncertainty_known` and `sensor_uncertainty_known` default to false; unknown bounds reject tracking/reference establishment. `Observation::uncertainty_bound_known` also defaults to false and makes the supervisor hold. A numeric zero alone is not certification. Tests explicitly mark zero timing uncertainty only in exact synthetic-clock cases.

The configured sensor position uncertainty bounds **one sensor reading**; the tracker adds half a sensor count for quantization. It must cover actual mounting, cyclic nonlinearity, and other applicable errors. Set sensor uncertainty in the chosen physical units. The supervisor adds velocity bound times current timestamp uncertainty and includes uncertainty in tracking/coupled residual decisions. AS5600 resolution does not establish installed accuracy.

`establish_reference(position, now_us, verified, physical_reference_uncertainty)` also requires a nonnegative finite bound on the physical reference procedure, in the same position units. Its default is NaN (unknown), so omitting this argument refuses reference establishment. Explicit zero is appropriate only for an exact synthetic reference or an independently justified exact bound; Home/Neutral uncertainty cannot silently become zero. The supplied physical `position +/- physical_reference_uncertainty` must apply at the captured encoder sample's effective timestamp and uncertainty interval, or the mechanism must be held throughout that interval. Include reference procedure timing/motion and metrology in the certificate. `now_us` is only a freshness check: certifying the physical position at the later function-call time is insufficient unless a separate age/motion bound connects it to the captured sample interval.

For observations after reference establishment, the tracker conservatively adds current single-reading uncertainty, the captured zero reading's uncertainty, the captured zero timestamp's possible motion error, and certified physical-reference uncertainty. The current timestamp uncertainty remains separate for the supervisor to add once:

```text
single_reading = configured_sensor_error + half_sensor_count
later_position_uncertainty = single_reading + captured_zero_single_reading
    + V_bound * captured_zero_timestamp_uncertainty + physical_reference_uncertainty
```

The zero sample itself reports the physical-reference procedure uncertainty because subtracting that identical captured reading cancels its sensor error at that instant. A later sample cannot assume the same cancellation. For example, a true89degree shaft reading90degrees at reference and a true91degree shaft reading90degrees later produces a measured relative change0 while the actual relative change is2degrees; both1degree reading errors must be included. Re-referencing replaces the captured uncertainty rather than accumulating an old reference's uncertainty again.

The sufficient unwrap gate is:

```text
dt_bound = time_since_previous_effective_sample + both_timestamp_uncertainties
maximum_motion = V_bound*dt_bound + 0.5*A_bound*dt_bound^2
                 + 2*sensor_uncertainty + one_sensor_count
require maximum_motion < half_revolution
```

An implausible shortest-path increment, invalid magnet/status, failed transfer, invalid timestamp, or aliasable gap revokes the reference. The next successful read only establishes a new single-turn baseline; it cannot recover the number of missing turns. A fresh verified physical Home/Neutral procedure is required before playback permission. The current implementation deliberately treats any explicit transfer failure as reference loss, even if a short gap might mathematically remain unwrap-safe. It never guesses lost turns from queued motion.

## Emitted history is not queued position

`record_emitted()` accepts observations of pulses already emitted on STEP, in the same reference coordinate as the encoder. It rejects a record whose timestamp is in the future. A queue tail or a planned position is not a substitute.

For an exact timestamp, lookup returns that recorded position and its uncertainty. Between timestamps, `preceding_linear_error` must bound deviation of the actual emitted-pulse position from the line between the records, including any unresolved direction/reversal behavior. It defaults to NaN, which blocks interpolation. The lookup adds the larger endpoint uncertainty to the supplied deviation bound. Reading counter endpoints does **not** prove the intermediate pulse trajectory was linear: a staircase needs an appropriate bound, and an unobserved reversal can make endpoint interpolation misleading. A conservative adapter can use the entire monotonic endpoint displacement as the bound when direction is proven; exact pulse-event history or tighter timing evidence may permit a smaller bound. Zero error in the constant-velocity tests describes their continuous synthetic trace, not real STEP pulses.

The history is finite. Missing/evicted brackets, wrong references, stale query time, unknown deviation bounds, or a gap beyond the configured maximum never produce a usable estimate. No interpolation crosses a reference reset. The supervisor independently requires the estimate's timestamp to equal the sample's effective timestamp. Retain raw and aligned residuals in integration diagnostics.

## Supervisor decisions

`motion_permission_enabled=false` returns `Monitor` and `attack_ready=false` regardless of synthetic inputs. No hardware-approved profile is supplied. `fault_latched=true` is the input default. The owner must latch every fault, cancel affected event generations, and complete reference/recovery procedures before explicitly clearing it. The stateless function does not perform that recovery or autonomously unlatch a fault.

| Enum | Meaning |
| --- | --- |
| `Disposition::Monitor` | Observation only; never a motion or attack permission. |
| `Disposition::Hold` | No proposed correction may run. Examples include stale/uncertain samples, missing history, pressed/unknown/expired clearance, queue edits before the frontier, or infeasible bounds/deadlines. A hold is not a request to freeze a motor abruptly. |
| `Disposition::PermitCandidate` | This particular candidate passed the model contract against the supplied snapshot. It is not an instruction to drive a motor, a general permit for another curve, or proof of physical safety/stability. |
| `Disposition::Fault` | Invalid configuration, latched fault, generation mismatch, invalid sensor, inconsistent history, excessive motor/coupled residual, or expired armed deadline. The owner must cancel attacks and perform the appropriate staged stop/recovery. |

The exhaustive `Reason` enum is in `supervisor.h`; `reason_name()` returns a readable name. `attack_ready` is a separate boolean and is false on every candidate decision. With no candidate, it can be true only for an explicitly armed current-generation attack, fresh aligned tracking, current clearance evidence matching the requested finger state, position within uncertainty-inclusive target tolerances, externally verified settling dwell, and a stopped current frontier. `ReadinessEvidenceMissing` blocks an absent, outdated, or differently associated settling certificate; `CurrentPoseUncertain` blocks a target mismatch or insufficient current-pose certainty.

`SettledEvidence` defaults to unverified. It must have `evaluated_us == now_us`, matching reference and plan generations, the exact attack target, tolerances at least as strict as the attack, and the requested finger state. Its `since_us` establishes the required dwell for that target; copying a historic settled flag onto another target does not qualify. The trusted owner must recheck the evidence at every readiness evaluation, including revoking it when new motion, a reference/plan change, sensor uncertainty, or a physical fault occurs. The current `CommitFrontier` must have `immutable_until_us == now_us`, zero velocity/acceleration within configured rest bounds, and a commanded position inside the attack's target tolerance. After a queue drains, the adapter must construct that current held-state snapshot; a stale frontier endpoint is insufficient.

Historical time-aligned tracking and current attack pose use different uncertainty bounds. Tracking compares the encoder with emitted position at its effective sample time. Readiness adds `V_bound * (now_us - effective_us)` to sensor and timestamp uncertainty, conservatively allowing all possible motion since the sample. Therefore a perfectly matching 4 ms old sample cannot certify a narrow current target at high permitted speed, even with a fresh settling certificate or an at-target command frontier. This intentionally conservative foundation has no stationary-motion predictor that can tighten that bound. A real adapter needs newer measurements or a separately validated estimator/stationary motion bound, rather than setting uncertainty or velocity to zero without evidence.

The owner must evaluate readiness again at the actual attack deadline; readiness now is not an enduring permission or a picker-contact timestamp. Settled/clearance evidence must come from a trusted state machine and measured behavior, not an unchecked UI toggle. This foundation does not itself certify acoustic timing or sustained zero velocity from one sample.

The coupled model is deliberately small: `theta_neutral = -k*x`, with a separately supplied current expected finger-depth offset. Both samples are compared with their own aligned emitted history. Their cross-axis sample skew is bounded conservatively using the configured axis velocity. This version does not support nonlinear trim curves, variable spool radius, backlash models, or tension dynamics. Such a model needs additional verified bounds before integrating a candidate generator.

## Candidate and queue contract

Each `CorrectionCandidate` contains one total-command and one nominal position curve per axis. Curves have six degree-five Bernstein control coefficients and share `[start_us,end_us]`; their difference is the correction. A generator outside this foundation must choose these curves and honor the score. The validator does not calculate a trajectory, choose gains, or guarantee catch-up.

The `CommitFrontier` is the exact state of the **command stream** at the earliest editable queue boundary, including every immutable software/native/peripheral commitment. A candidate must begin exactly there with the same position, velocity, and acceleration and matching reference/plan generations. A future gap without a modeled trajectory is rejected. This future frontier is not the current noisy measured position.

The convex-hull property of Bernstein polynomials gives conservative whole-segment bounds: position lies within its control coefficients; velocity, acceleration, and jerk lie within the respective derivative-control coefficients. The validator checks total physical position/V/A/J, correction position/V/A/J, the continuous coupled release path, and zero terminal velocity/acceleration. It then requires room for the supplied settling reserve before both the preparation deadline and any armed attack deadline. This is conservative and can reject a feasible curve. Floating-point arithmetic and derivative checks are not a formal verified controller or motor-torque proof.

Correction is permitted only with fresh tracking, known uncertainty, a known released state, current matching clearance evidence that remains valid through the candidate, and a geometry-consistent released path. Pressed-finger horizontal correction is vetoed. The physical release envelope must already account for the mechanism's permissible motion, actual clearance, uncertainty, control error, and stop behavior; commanded shaft geometry alone does not establish it. A later adapter must invalidate evidence immediately when a jam, driver alarm, sensor/reference fault, or changed mechanics makes it unreliable. Motor-shaft sensors cannot independently detect a belt jump, rope slip, or force/clearance error downstream.

The score deadline stays fixed. A hold/fault never means “extend this note,” “run old attacks late,” or “catch up in a burst.” Stopping, skipping, or rejoining requires an explicit coordinator policy, a new valid future event generation, and sufficient release/travel/press/settle time. This library does not implement that coordinator.

## Commissioning and future driver integration

No controller gain is implemented. Every numerical limit in `tests.cpp` is an illustrative **uncommissioned synthetic fixture** for deterministic software checks. It is not a default for the physical machine. No PID/servo stability, motor maximum speed, carriage accuracy, release clearance, force, current/temperature, or musical onset precision has been physically validated. Each string needs its own mechanics, fret/pitch, depth, and timing calibration; changed string gauge/tension/tuning requires rechecking the affected envelope.

A future ESP32 adapter needs: measured sensor/filter/timestamp uncertainty, per-axis references, error-bounded emitted STEP history, measured queue commitment and atomic pair commit behavior, bounded feeder/sensor task timing, driver-specific pulse/direction limits, a calibrated safe stop/hold policy, fresh driver alarms, measured clearance and settled evidence, a candidate generator using reserved control authority, and a tested deadline/recovery coordinator. More frequent I2C polling and larger fault thresholds do not supply those missing properties.

With a closed-loop stepper driver, the fast rotor loop can live inside the driver while this policy retains musical/coupled-path/fault supervision. The exact driver must support the chosen motor/encoder/electrical interfaces; the I2C AS5600 cannot be assumed compatible with a quadrature-only feedback input. Input filtering, internal following error, in-position/FAULT output latency, stop/disable behavior, and actual settling must be commissioned. A motor servo still cannot observe downstream belt/rope slip or guarantee pressing force.

Never recover by resetting private queue positions to an encoder reading while pulses remain committed. That destroys the relationship between score, queue, emitted commands and physical reference; already-buffered pulses can still execute on the old trajectory, and independent axis resets can break rope following or direction timing. A hardware implementation must coordinate stop/drain or a validated atomic suffix replacement, preserve emitted history, invalidate affected musical generations, re-establish references when necessary, and resume only at a newly planned future boundary.

## Test coverage and limits

Deterministic tests cover positive/negative wraps, aliasable missing intervals, invalid magnet/transport/status/raw timestamps, unknown uncertainty, unknown/known physical-reference bounds, the opposing1degree reference/current-reading error counterexample, captured zero timestamp uncertainty, reference/boot/plan changes, certified/uncertified interpolation, history staleness/gaps, constant quantization noise plus lag, aligned versus unaligned residuals, queue frontier edits, q/v/a continuity, whole-segment V/A/J and trim/travel bounds, coupled geometry, pressed/unknown/expired clearance vetoes, fixed-deadline failure, armed settling readiness, current frontier/target mismatch with old or fresh samples, age-expanded current-pose uncertainty, settling-certificate association/freshness, and nonfinite/overflow inputs. Five hundred seeded curve cases check conservative position/derivative bounds against interior samples and finite differences.

These tests exercise software contracts under their stated model and input certificates. They do not validate the actual plant or replace unloaded/loaded fault injection, independent carriage measurements, clearance inspection, timing metrology, or recording acoustic note attacks.
