# Encoder feedback, bounded correction, and recovery for two guitar strings

Research date: 2026-12-03. Scope: architecture and commissioning notes only; no runtime files changed. Latest user-confirmed configuration relayed by coordinator: classic ESP-WROOM-32 / ESP32S CP2102 boards; new slider sensors are AS5600, mounted on the BACK OF THE MOTOR SHAFT. E4/B3 is a possible example, but the user permits a different second string/tuning: the control policy must be pitch independent. Recommended arrangement is one ESP32 per string, with one slider-shaft AS5600 and one press-shaft AS5600 on separate I2C buses per node. Each string needs independent mechanical and pitch calibration. Recommendations and calculations below are engineering inferences, not validated controller gains, physical accuracy, or demonstrated maximum speeds.

## What can the encoders observe, and what do the current firmware and sensor specifications establish?

### Takeaway

Keep separate representations of score position, queued commands, pulses actually emitted, measured motor angle, and inferred carriage/finger position. Two motor-shaft encoders can detect a motor falling behind its STEP stream, but cannot establish exact carriage position, rope tension, finger clearance, or successful fretting after downstream slip, stretch, backlash, or changing spool radius.

### Cited Findings

- Current pulse position is accumulated from counters connected to STEP and DIR; `FasTimed<2,64>` supplies two coordinated command streams. `start()` fixes direction for an entire monotonic move, uses positive local pulse counts, and waits for both queues/peripherals to drain before direction changes. These are command-observation and pulse-generation mechanisms. [Local pulse_engine.cpp](C:/Users/nuamy/Desktop/self%20playing%20guitar%202/firmware/guitar_robot/pulse_engine.cpp:33)
- `encRaw()` reads AS5600 RAW ANGLE at 0x0C, two bytes, address 0x36. `encUpdate()` adds the shortest wrapped difference; an I2C failure invalidates the reference. Sampling is requested every at least 4 ms from the main loop, using a 400 kHz Wire bus and 2 ms timeout. STATUS, AGC, and MAGNITUDE are not read by this implementation. [Local controller.cpp](C:/Users/nuamy/Desktop/self%20playing%20guitar%202/firmware/guitar_robot/controller.cpp:185), [loop/setup](C:/Users/nuamy/Desktop/self%20playing%20guitar%202/firmware/guitar_robot/controller.cpp:803)
- Existing automatic correction occurs only while idle, neutral, released, and not picking; it waits 200 ms, accepts errors over 0.5° and below 10°, and limits attempts to three. Song execution instead checks physical-shaft error at release/press/attack and applies moving/settled fault guards; this is not continuous trajectory feedback. [Idle correction](C:/Users/nuamy/Desktop/self%20playing%20guitar%202/firmware/guitar_robot/controller.cpp:508), [song guards](C:/Users/nuamy/Desktop/self%20playing%20guitar%202/firmware/guitar_robot/song_player.h:200)
- Manufacturer datasheet v1-06, 2018-06-20: AS5600 reports a 12-bit single-turn angle; address is 0x36; system best-fit INL is ±1° under specified alignment conditions. RAW ANGLE is unscaled; ANGLE has 10-LSB boundary hysteresis. STATUS contains MD/ML/MH; AGC and MAGNITUDE provide diagnostics. [Manufacturer PDF URL](https://look.ams-osram.com/m/7059eac7531a86fd/original/AS5600-DS000365.pdf), [manufacturer document read via mirror, pp. 8, 18–20](https://www.flywing-tech.com/blog/wp-content/uploads/2026/03/AS5600_DS000365_5-00.pdf)
- The same datasheet specifies nominal sampling period 150 µs; SF filter step-response delays 2.2/1.1/0.55/0.286 ms correspond to RMS noise 0.015/0.021/0.030/0.043°. Fast filtering is threshold dependent. HYST permits 1–3 LSB; low-power polling periods are 5/20/100 ms. [Manufacturer document, pp. 5, 7, 28–31](https://www.flywing-tech.com/blog/wp-content/uploads/2026/03/AS5600_DS000365_5-00.pdf)
- Motor/load transmission elasticity and backlash can impair load position and cause oscillation. A load encoder plus a motor encoder permits a deliberately tuned dual-loop controller; adding a second position loop without considering the mechanics is not automatically stable. [maxon, “EPOS4: Dual loop control,” updated 2024-08-29](https://support.maxongroup.com/hc/en-us/articles/360012314820-EPOS4-Dual-loop-control)
- Direct linear feedback avoids intervening mechanical elements in the position measurement. [HEIDENHAIN encoder overview, accessed 2026-12-03](https://www.heidenhain.com/products/encoders)
- The local matched-motion document uses 80 mm/rev slide travel and a 15.8 mm effective spool diameter, with a shared progress curve chosen from both axes' actual segment deltas. Its older example includes a 70% margin, while the newer website-test document explicitly removes automatic 70% reduction. Trial values 1000 mm/s, 5712.2 mm/s², 864°/s, 2000°/s² are candidate/test values; simulations and compilation do not establish assembled-machine maxima. [MATCHED_MOTION.md](C:/Users/nuamy/Desktop/self%20playing%20guitar%202/docs/MATCHED_MOTION.md), [WEBSITE_MOTION_TESTS.md](C:/Users/nuamy/Desktop/self%20playing%20guitar%202/docs/WEBSITE_MOTION_TESTS.md)

### Inferences

- For this confirmed motor-back-shaft mounting, the slider encoder observes rotor motion. A loose pulley grub screw, belt tooth jump, belt/carriage attachment slip, belt stretch, carriage compliance, or flex after that shaft can leave motor angle correct and carriage wrong. The press encoder similarly cannot measure rope slip/stretch, layer-dependent spool radius, or finger/string contact. A wheel that rolls against the carriage would still need a no-slip justification; a direct linear scale is stronger evidence of carriage position. This follows the motor/load observability distinction in the maxon and HEIDENHAIN sources.
- Retain homing/reference switches and explicit press-neutral establishment. If exact carriage assurance is needed, add a directly measured carriage reference/scale or periodic independent measurements; motor encoders alone cannot supply it. Establish release clearance physically at all relevant frets and loads. A shaft-angle release state is only a calibrated proxy for clearance.
- With 1600 pulses/rev, a slide pulse corresponds nominally to 80/1600 = 0.05 mm; a press pulse is 360/1600 = 0.225°. These are command increments, not guaranteed physical increments. A 12-bit sensor count corresponds to 80/4096 = 0.01953 mm at the slide shaft, 360/4096 = 0.08789° at the press, and pi·15.8/4096 = 0.01212 mm of ideal rope. Manufacturer ±1° angular nonlinearity alone maps nominally to ±0.222 mm at an 80 mm/rev pulley; mounting/transmission errors add to it. Resolution must not be advertised as accuracy. Calculations use the local geometry and cited manufacturer resolution/INL, not machine measurements.
- Read back and log the actual sensor configuration after boot; deliberately select normal-power operation and a measured filter setting. Use RAW ANGLE consistently for software turn accumulation. Do not assume “RAW” means an infinitely fast, noise-free, time-stamped measurement or automatically bypasses every internal delay.
- A good angle read requires more than an ACK: valid magnet status, bounded age, plausible motion, valid turn count/reference, and configured polarity/scale. Periodically track AGC/MAGNITUDE across a full revolution to find air-gap/magnet misalignment issues. Do not use OTP burns as routine controller configuration.

### Gaps

- No measured encoder mounting eccentricity, magnet grade/air gap, cyclic angle calibration, belt stiffness/slip, spool effective-radius variation, finger clearance, pressing force, or load-dependent positioning accuracy is available.
- Sensor filtering on the actual board, effective dynamic phase lag of the specific RAW ANGLE readout/configuration, and worst-case main-loop sampling jitter have not been measured. Datasheet step settling times are not a measured closed-loop bandwidth or a pure transport-delay constant.
- The current official ams product URL redirects to an unrelated corporate announcement and the official PDF failed through the research fetch tool. The cited mirror contains the manufacturer-authored v1-06 document; publication date and revision were verified from its pages. No newer AS5600 revision or new-sensor production accuracy was established.

## How should sampling, timestamps, multi-turn unwrapping, and the two-node sensor buses work?

### Takeaway

Use two I2C buses on each classic ESP32, one AS5600 per bus, and carry measured sampling times and validity into control decisions. Reject ambiguous multi-turn histories instead of guessing the turn count from the command position; distinguish the 4 ms application polling interval from the sensor's own measurement/filter dynamics.

### Cited Findings

- Classic ESP32 has two I2C controllers; official documentation supports standard/fast mode up to 400 kHz and stresses external pullups and bus capacitance. [Espressif ESP-IDF ESP32 I2C guide, stable v6.1.1 as accessed 2026-12-03](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/i2c.html)
- TCA9548A provides eight selectable downstream I2C channels to resolve duplicate target addresses; its maximum bus frequency is 400 kHz. RESET deselects channels and can isolate a stuck downstream bus. [TI datasheet SCPS207H, revised 2024-09, pp. 1, 18](https://www.ti.com/lit/ds/symlink/tca9548a.pdf)
- ESP32 PCNT counts configured electrical edges and can decode quadrature using edge/level signals; overflow handling, finite hardware resources, glitch filtering, and ISR restrictions need explicit handling. [Espressif ESP32 PCNT guide, stable v6.1.1 as accessed 2026-12-03](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/pcnt.html)
- Present code retains no timestamp with an AS5600 angle; the error is the current emitted press-pulse coordinate minus the last measured shaft angle. A late sample is thus compared with a newer command position. [controller.cpp `encError()`](C:/Users/nuamy/Desktop/self%20playing%20guitar%202/firmware/guitar_robot/controller.cpp:202)

### Inferences

- Recommended first arrangement for two strings: each node owns its two motors, one slide AS5600 on bus 0 and one press AS5600 on bus 1. Shared 0x36 addresses no longer conflict. Choose exposed GPIOs after an actual pin/resource audit; 21/22 are already the current press bus and other GPIOs are needed for STEP/DIR/EN, home, picking, and inter-node communication. Do not infer a pin map from the ESP32S marketing label alone.
- If all four AS5600s are later attached to one controller, two buses alone cannot isolate four identical fixed-address devices. A one-hot mux arrangement with one encoder per channel is viable; selecting multiple channels that contain 0x36 devices simultaneously recreates the collision. Another option is a different sensor interface with quadrature or separately selected SPI devices, after validating the particular part, electrical levels, resolution, edge rate, latency, resource use, and cable requirements. Existing AS5600 parts do not acquire SPI/quadrature merely by changing firmware.
- I2C wire-time lower bound for a pointer write plus two-byte read is 45 clocks = 112.5 µs at 400 kHz; selecting a mux channel adds 18 clocks = 45 µs. Four reads through a mux therefore consume at least 0.63 ms per scan before START/STOP spacing, software, diagnostics, retries, and scheduling. A contiguous STATUS+two-angle-byte read adds nine clocks per sensor: at least 0.72 ms/four-sensor scan. These are arithmetic lower bounds from the described protocol, not measured software timings or promises that a 1 kHz four-sensor loop is practical.
- Timestamp `t_begin`, `t_end`, and an estimated `t_effective` with uncertainty for each read. The read midpoint is a host-transaction timestamp approximation, not the sensor's actual sample instant. Characterize the filter/read phase empirically and compare against a timestamped emitted-command history at the same effective time. Keep both raw and delay-compensated residuals in logs, so compensation cannot hide a true fault. Predicting current/future angle from velocity introduces model uncertainty that must grow with sample age.
- For shortest-path unwrap, require `omega_bound*dt + 0.5*alpha_bound*dt² + uncertainty < 180°`, using a conservative physical bound and the elapsed interval between trusted effective samples. This is a sufficient conservative condition, not a complete sensor fault detector. At constant 1000 mm/s on an 80 mm/rev slider, speed is 12.5 rev/s = 750 rpm = 4500°/s: 18° per 4 ms and the ideal half-turn interval is 40 ms. At 864°/s press speed it is 3.456° per 4 ms and 208.3 ms per half-turn. Acceleration, uncertainty, and safety margin shorten permitted gaps. A failed or excessively late read can invalidate the turn history even if later reads acknowledge successfully.
- Single-turn angle cannot identify how many whole turns happened during an ambiguous gap, a disconnected sensor, manual unpowered movement, or reboot. Command-predicted unwrap may support diagnostics but is not proof of physical motion during a fault. Mark `turns_valid=false`, inhibit attacks/correction, and re-establish reference. Persisting the last software count does not solve unknown movement while power is absent.
- At 4500°/s, a hypothetical effective delay of 2.2 ms produces 9.9° apparent motion error; at 864°/s it produces 1.90°. A full additional 4 ms stale interval adds 18° or 3.456°. This illustrates why timestamps matter; do not identify datasheet step-response delay with the true application group delay. More polling cannot remove internal delay or improve static INL.
- Do not perform blocking I2C in the pulse ISR. Schedule bounded sensor work and pulse feeding so both deadlines are met under USB/serial/logging load. Separate buses do not imply simultaneous host reads. For any future SPI/quadrature replacement, sample-time skew and counter rollover still matter.

### Gaps

- Pin choices, two-controller Arduino `TwoWire` behavior for the installed core, measured bus timings/timeouts under all four sensors, pullups, cable lengths, noise immunity, shared-ground behavior, and end-to-end control-task WCET remain commissioning work.
- No maximum-speed guarantee for this mounted AS5600 system is established by the datasheet's sample period. Neither 750 rpm nor the trial shaft speed should be treated as a proven noise/latency/unwrap-safe operating envelope without measurement.

## How can bounded feedback improve tracking without breaking smooth motion, rope following, or rhythm?

### Takeaway

Retain an absolute musical timeline and a nominal synchronized feedforward trajectory, then add a small, slew-limited correction within reserved velocity/acceleration/jerk headroom. Replan only from the earliest command boundary that can actually change; forcing measured position into software counters or appending abrupt “catch-up steps” is not a closed-loop solution.

### Cited Findings

- Local planning uses a shared normalized progress function, either quintic or a seven-phase jerk-limited S-curve. Actual slide/press deltas, speed limits, acceleration limits, geometry, and trim segments determine duration. The low-level pulse engine subsequently sets very high internal ramp limits; it relies on its supplied timed trajectory for shape. [motion_math.h](C:/Users/nuamy/Desktop/self%20playing%20guitar%202/firmware/guitar_robot/motion_math.h), [smooth_cruise.h](C:/Users/nuamy/Desktop/self%20playing%20guitar%202/firmware/guitar_robot/smooth_cruise.h), [pulse_engine.cpp](C:/Users/nuamy/Desktop/self%20playing%20guitar%202/firmware/guitar_robot/pulse_engine.cpp:114)
- The installed library advertises version 2.0.1 and contains a local experimental `FasTimed`. Each waypoint is constant rate, no ramp is invented, planned position is not live position, HORIZON counts pending chunks, `actualTicks()` reports committed duration, reversals require the axis already stopped, and `syncFromSteppers()`/`setCurrentPosition()` drop unissued chunks. [Local FasTimed.md](C:/Users/nuamy/Documents/Arduino/libraries/FastAccelStepper/extras/doc/FasTimed.md), [FasTimed.h](C:/Users/nuamy/Documents/Arduino/libraries/FastAccelStepper/src/FasTimed.h), [library.properties](C:/Users/nuamy/Documents/Arduino/libraries/FastAccelStepper/library.properties)
- Online trajectory generation from arbitrary position, velocity, and acceleration states under velocity/acceleration/jerk bounds and multi-axis time synchronization is a documented algorithmic approach. It is trajectory generation, not proof of plant stability. [Berscheid and Kröger, RSS 2021, revised 2021-06-23](https://arxiv.org/abs/2105.04830)
- Integrator windup occurs with saturation; back-calculation and conditional integration are established mitigation approaches. [Åström and Rundqwist, ACC 1989, DOI](https://doi.org/10.23919/ACC.1989.4790464), [original paper](https://skoge.folk.ntnu.no/puublications_others/1989_Astrom-Rundqwist_anti-windup_ACC-conference.pdf), [MathWorks executable anti-windup example, accessed 2026-12-03](https://www.mathworks.com/help/simulink/slref/anti-windup-control-using-a-pid-controller.html)
- The current song scheduler anchors attacks to `songEpoch + accumulated slot time` and stops if a beat deadline is missed by more than the existing 25 ms policy. It verifies release before travel and press/settle before attacks. That 25 ms is an existing software policy, not a newly validated musical acceptance criterion. [Local song_player.h](C:/Users/nuamy/Desktop/self%20playing%20guitar%202/firmware/guitar_robot/song_player.h:133)

### Inferences

- Model five distinct quantities: nominal score trajectory `q_ref(t)`; editable planned setpoints; immutable committed setpoints; emitted pulse history `q_emit(t)`; encoder-derived measured state `q_hat(t)` with uncertainty. Keep reference zeros and correction offsets explicit. Never reset pulse counts to encoder angle while in flight, because that destroys evidence and confuses the queued path.
- Two useful residuals have different meanings: `e_track = q_ref(t_effective)-q_meas`, and `e_motor = q_emit(t_effective)-q_meas`. The first includes intentional/normal tracking dynamics; the second compares the physical rotor against the commands actually emitted. Neither alone proves a jam, nor does either reveal downstream slip. Use state-specific limits and timestamps instead of merely increasing `encMoveDeg`.
- Define nominal axes in physical units: slider `x` mm and press shaft `theta` degrees. Existing geometry gives `theta_neutral(x) = -k*x*follow + trim(x)`, `k=360/(pi*15.8)=7.25263°/mm`, plus a finger-depth offset. Correct the desired physical carriage position and derive compatible rope following from that corrected path. Do not independently correct the slide while leaving rope following tied to the old slide path.
- For released travel, maintain a calibrated clearance constraint `theta - theta_neutral(x)` within a verified release envelope; propagate position uncertainty into that envelope. For nonlinear trims, `theta_dot = g'(x)*x_dot + depth_dot`, `theta_ddot = g'(x)*x_ddot + g''(x)*x_dot² + depth_ddot`; jerk adds further terms. Piecewise-linear trim slope changes therefore need smoothing or explicit stops/bounded transitions. Endpoint synchronization alone does not prove continuous clearance. Shafts alone cannot verify actual rope tension/finger gap.
- With ideal 100% following and no trim slope, 864°/s permits at most 864/k = 119.129 mm/s slide speed; 2000°/s² permits at most 2000/k = 275.762 mm/s², before jerk, rounding, clearance, correction reserve, or load margin. A requested 1000 mm/s carriage move would demand approximately 7252.63°/s on the press shaft, exceeding that trial press setting by a large factor. No feedback controller removes this kinematic bottleneck. Geometry changes require mechanical reevaluation, not only new software limits.
- Reserve physical headroom before enabling trim: nominal demand plus correction must satisfy axis bounds at every instant. A simple sufficient allocation is `|v_ff|+|v_trim|<=V_validated`, likewise acceleration and jerk; a coupled planner can use a less conservative feasible-set check. If feedforward already consumes all available speed/torque, correction has no guaranteed ability to catch up. Torque/current, supply voltage, resonance, and load also limit attainable motion beyond kinematic bounds.
- Begin commissioning with bounded proportional position/velocity trim and no integral term. Smooth the trim target through a constrained trajectory filter; bound its position offset, velocity, acceleration, jerk, duration, and cumulative correction. Filter velocity estimation; do not differentiate raw quantized angle without considering noise. Use a measured noise/quantization deadband with hysteresis, minimum dwell, and bounded correction attempts/energy so rest does not hunt. A deadband sacrifices some residual accuracy; it cannot guarantee zero error.
- Add integral action only if identification shows a persistent bias that should be corrected dynamically. Clamp/back-calculate against the ACTUAL applied trim after all limits, queue availability, and coupled constraints; freeze/reset on stale sensors, reference loss, faults, saturation in the wrong direction, and mode changes. Transition modes without a command jump. Repeatedly integrating the same sample or an unapplied queued command is not valid anti-windup.
- The local feeder makes roughly 0.5 ms chunks (`TICK_US=50`, `chunkCount≈total/10`) and may hold 64 pending chunks: about 32 ms of software horizon, plus native queue/peripheral commitments. Do not call this a measured fixed total latency. Queue depth is a time-horizon problem, not just an entry-count problem. Expose `immutable_until_us` and the commanded position/velocity/acceleration at that boundary. Do not rewrite pending library internals while hardware is executing them.
- For online correction, either (A) redesign and validate a short, bounded, editable trajectory horizon with a common commit frontier for each slide/press pair, or (B) retain the current monotonic backend and restrict corrections to safe stopped boundaries while a driver closes the fast motor loop. An in-flight reversal is not supported by the present wrapper; it requires a coordinated bounded stop before reversing. Shrinking buffers improves responsiveness but increases underrun risk, so measure and budget both.
- Replan a continuous transition from the committed boundary state into an updated feasible trajectory, not from a noisy current measurement directly into the already-buffered future. Predict the plant to the boundary with explicit uncertainty, retain a continuously evolving trim state, and reject replans whose deadline or clearance cannot be met. A jerk-limited generator helps produce feasible setpoints but does not make delayed feedback stable or verify motor torque. A pure delay contributes phase `-2*pi*f*tau`; identify the plant/delay and verify stability margin before choosing loop bandwidth or gains.
- Keep attack deadlines on the original shared epoch. Feedback may use available preparation slack; it may not silently stretch a note interval, shorten another string's sustain, or execute expired attacks in a burst. If readiness is not achieved by the chosen preparation deadline, invalidate that attack and downstream plans that assumed it; apply the agreed stop/rejoin policy. A common acoustic attack needs calibrated picker response timing in addition to common command timestamps.

Proposed module contract and pseudocode (design sketch only; no gains or real-time feasibility validated):

```text
EncoderSample:
    raw_angle, unwrapped_angle, t_begin, t_end, t_effective, time_uncertainty
    magnet_ok, communication_ok, turns_valid, reference_id, sample_sequence
AxisEstimate:
    position, velocity, uncertainty, sample_age, reference_id
CommitFrontier:
    immutable_until_us, q_commanded[], v_commanded[], a_commanded[], generation
TrackerLimits:
    validated_axis_V_A_J, trim_offset_V_A_J, correction_time_budget
    state_specific_residual_envelopes, freshness/unwrap_bounds, clearance_envelope
Readiness:
    all_references_valid, sensors_fresh, released/pressed_envelope_satisfied
    settled_for_required_duration, predicted_deadline_feasible, driver_faults_clear

on_sensor_sample(sample):
    validate communication + magnet diagnostics + freshness + physical increment
    unwrap only if half-turn bound is provably satisfied
    if invalid: latch reference/measurement fault; do not invent missing turns
    estimate state; compare measured angle with time-aligned emitted pulse history
    retain raw sample and both residuals in bounded diagnostic log

on_control_tick(now):
    capture latest estimates, sample ages, pulse snapshot, and common commit frontier
    if safety/reference/driver/queue fault: transition recovery state; return
    evaluate musical preparation deadline and physical clearance uncertainty
    if deadline infeasible: invalidate attack generation; transition recovery; return
    if trim permitted for this state:
        target_trim = bounded_feedback(time_aligned_error, estimated_velocity)
        trim = constrained_filter(previous_trim, target_trim, available_V_A_J)
        construct corrected slide + geometry-consistent rope trajectory
        replan continuously from frontier state, preserving immutable prefix
        verify bounds, direction changes, clearance, deadline, queue invariants
        atomically commit only the validated suffix with matching generation
    readiness = evaluate_measured_state_and_hold_time()

on_attack_due(event):
    fire only if event generation is current, deadline valid, and readiness true
    otherwise invalidate/stop according to explicit musical policy; never catch-up burst
```

### Gaps

- No P/PI/PD gain, deadband, bandwidth, estimator setting, trim magnitude, jerk limit, queued horizon, or end-to-end deadline in this sketch has been validated on this machine. They require identified mechanics and recorded timing, followed by conservative unloaded then loaded commissioning.
- A simulation can verify queue/frontier contracts and bound enforcement under a modeled plant; it cannot validate real motor torque, resonance, magnet accuracy, acoustic attack timing, rope clearance, or safety of recovery.
- The local library version number does not identify the custom `FasTimed` implementation. Pin/archive actual local source, core version, and backend configuration when implementing/testing; upstream documentation alone does not specify these modifications.

## When is a discrepancy normal lag, recoverable tracking error, or a fault, and what recovery preserves the score?

### Takeaway

Small predictable lag can be corrected inside a measured envelope; persistent or implausible disagreement, poor observability, saturation, ambiguous turn count, or lost clearance must stop normal attacks. Recovery is staged and time bounded, and late future musical events must be canceled or explicitly replanned.

### Cited Findings

- Current trajectory faults and unexpected home activation stop both local axes and invalidate references; current song faults clear playback and may invalidate press reference. Current tests suspend idle correction so correction cannot hide a failing physical test. [controller.cpp](C:/Users/nuamy/Desktop/self%20playing%20guitar%202/firmware/guitar_robot/controller.cpp:342), [song_player.h](C:/Users/nuamy/Desktop/self%20playing%20guitar%202/firmware/guitar_robot/song_player.h:102), [WEBSITE_MOTION_TESTS.md](C:/Users/nuamy/Desktop/self%20playing%20guitar%202/docs/WEBSITE_MOTION_TESTS.md)
- A documented encoder-mismatch design considers absolute sensor error, mechanical backlash/elasticity, correct gear ratio, discrepancy magnitude, and persistence time. It stresses testing maximal intended dynamics/load and keeping detection settings close to valid-operation needs; this is supporting methodology, not a certified safety function for this guitar. [Synapticon safe-position discrepancy documentation, accessed 2026-12-03](https://doc.synapticon.com/circulo_safe_motion/smm/lw2/safe_position_lw2.htm?TocPath=Compatibility+and+Requirements%7CSafe+Torque+Off+-+STO%7C_____8)

### Inferences

- “Reversible lag” should mean a repeatable transient whose time-aligned residual, velocity relation, recovery time, and settled error stay within a measured envelope. Settled offset consistent with a missed step is stronger evidence of loss than a moving peak, but shaft data alone still cannot identify every mechanical cause. A jam may show emitted pulses with little shaft progress plus growing residual/trim saturation; a slipping belt may show healthy shaft tracking. Wrong polarity, units, turn count, stale data, queue accounting, and loose magnets can imitate mechanical faults.
- Separate measurement fault, turn/reference fault, command/pulse fault, following-error fault, clearance fault, limit-switch fault, driver fault, and musical deadline failure. Preserve reason, timestamp, axis/string, raw and aligned residuals, sample age, pulse history, queue frontier, trim saturation, and event generation. Do not persist a new “calibration” to hide an unexplained discrepancy.
- Proposed states:
  - `UNREFERENCED`: inhibit playback; acquire fresh sensor diagnostics, slide Home and press Neutral through verified procedures.
  - `READY/TRACKING`: accept only proven-feasible events; bounded trim allowed inside state-specific measured envelopes.
  - `DEGRADED`: small correctable residual/freshness warning while validity remains intact; reduce or freeze trim as appropriate, recompute feasibility, and reserve a strict correction time budget. Do not keep raising limits.
  - `CONTROLLED_STOP`: cancel attacks and request a bounded stop of both coupled axes while preserving their geometry/clearance constraint. Include already committed motion in the stopping-distance calculation. A controlled stop cannot be promised after a hard jam or driver failure.
  - `FAULT_HOLD`: stop accepting movement; choose hold/brake/disable based on the actual mechanical safe state. Blindly removing motor torque may drop a loaded mechanism. Do not automatically command a release if clearance/path is unknown.
  - `REACQUIRE_REFERENCE`: after the cause is cleared, inspect as needed, then Home/Neutral and verify repeatability. No high-speed catch-up on a guessed coordinate.
  - `REJOIN_READY`: rebuild events from fresh measured state and a future shared musical boundary, with release/travel/press/settle lead time on each node; explicitly choose pause/restart/skip behavior. Expired event generations stay invalid.
- For a correctable small residual in preparation, the bound is “can the measured state enter readiness before the fixed deadline under remaining limits?”, not “is error below a looser arbitrary angle?” If no, suppress the attack/stop performance. Continuous play with arbitrary disturbances and fixed rhythm has no general guaranteed catch-up solution.
- A fault on one string must notify the coordinator and invalidate pending shared attacks. Whether an independent healthy string can continue is a product/music policy requiring proof of mechanical independence; default coordinated performance should stop affected coupled plans rather than leave the other node acting on stale assumptions. Do not restart a node alone while it still holds stale queued timestamps from the old epoch.
- Actual stop policy must cover loss of inter-node communication, one node reset, stale time synchronization, and a driver alarm. Sequence numbers, event generations, arming handshake, timeout, and explicit fault-latched readiness should make an old command incapable of resuming after reconnect.

### Gaps

- No measured safe stopping envelope under jam/power failure, no independent tension/force/clearance sensor, and no established hold-versus-disable policy are available. Treat these as commissioning gates, not software claims.
- The user has not selected an audible recovery policy (stop/restart versus coordinated skip/rejoin). Firmware should expose an explicit policy and never infer permission for silent rhythm changes from encoder error.

## Should fast motor feedback move into a closed-loop driver, and what tests must precede performance claims?

### Takeaway

A documented closed-loop stepper drive can move the fast motor loop below the ESP32 queue/sampling path while the ESP32 retains score timing, coupled path planning, and readiness/fault supervision. It still cannot correct unobserved downstream belt/rope slip, supply missing torque, guarantee clearance, or guarantee acoustic timing.

### Cited Findings

- Leadshine CS-D508 documents STEP/DIR command input, a motor-encoder input, configurable fault/in-position/brake output, and following-error protection. Its v3.1 manual is dated 2018-10. It requires a compatible two-phase motor and quadrature rotary encoder, nominally 500–5000 lines (2000–20000 counts/rev), and specifies electrical/timing requirements including approximately 5 V input levels, at least 2.5 µs pulse width, and 5 µs direction setup. The existing I2C AS5600 does not match that quadrature input. [Manufacturer CS-D508 manual, revision 3.1](https://www.leadshine.com/upfiles/downloads/6a05fc89c7f263374eafe258220c3463_1665569910600.pdf)
- The current manufacturer CS-D508 page describes its motor position loop, fault output and following-error protection. These are manufacturer capabilities/claims, not independent proof that this guitar will never lose steps. [Leadshine CS-D508 product page, accessed 2026-12-03](https://www.leadshine.com/product-detail/closed-loop-stepper-drive/closed-loop-stepper/CS-D508.html)
- CS-D-series software parameters include command-pulse filter time and maximum following error; these affect response and protection and are not musical synchronization guarantees. [Manufacturer software manual](https://www.leadshineusa.com/UploadFile/Down/CS-D%20Series%20Software%20Manual_V1.0.pdf)
- TMC5160 lists an ABN encoder interface, StallGuard2 load detection, and a motion controller. The mere presence of an encoder interface or sensorless stall detection does not establish that a complete load-position servo is implemented. [Analog Devices TMC5160 product documentation, accessed 2026-12-03](https://www.analog.com/en/products/tmc5160.html)
- Existing movement tests perform coordinated fret hops and loaded press/release tests, record encoder peaks/settled errors, and include a final home-return check. A round trip can miss canceling losses and does not continuously measure carriage position. Native tests and compilation do not establish physical maxima. [Local WEBSITE_MOTION_TESTS.md](C:/Users/nuamy/Desktop/self%20playing%20guitar%202/docs/WEBSITE_MOTION_TESTS.md)

### Inferences

- Decision for the confirmed present hardware: keep the two-node/two-I2C-bus arrangement, add timestamped monitoring and bounded supervisory correction first, and commission conservatively. If required correction bandwidth exceeds the measured AS5600/ESP32/queue-delay envelope or repeated loss persists despite mechanical/current/trajectory fixes, evaluate a compatible closed-loop motor+driver package. The CS-D508 is an architectural example with primary documentation, not a purchase recommendation; voltage/current/motor/encoder compatibility, dimensions, availability, local source support, alarm wiring, pulse filtering, and tested response must be checked for the exact candidate.
- A driver that closes the rotor loop can correct certain rotor tracking errors without waiting for a high-level queue edit, but it needs measured settling and following-error behavior. Retain AS5600 only as optional independent supervision if useful; do not assume it can connect to a quadrature-only driver. Route hardware driver faults into local motion/attack inhibition and coordinator status. In-position output alone cannot verify carriage position after a belt slip or correct pressing force.
- Proposed commissioning gates and acceptance tests (all limits must be agreed from musical/mechanical needs and measurement; numbers below are recorded quantities, not new pass thresholds):
  1. **Static metrology**: verify positive/negative directions and scale, full-turn cyclic error, MD/ML/MH/AGC over travel, motor-to-carriage relationship from both directions, belt backlash/slip, rope effective radius, actual release clearance, and repeatable Home/Neutral. Measure carriage independently at several frets. Reject a physical-observability claim that motor angle alone cannot test.
  2. **Timing metrology**: log per-sensor read start/end, actual intersample maxima and missed reads, bus timeouts, effective lag versus a reference, sample skew, main-loop/feeder worst-case execution, queue horizon/immutable frontier, emitted STEP timing, and picker command-to-string-contact delay. Exercise USB, logging, both strings, long moves, short reversals, and dense scores together.
  3. **Open-loop baseline**: record unloaded and loaded trajectories at conservative settings; separate score reference, committed command, emitted pulses, and shaft/carriage measurements. Record moving and settled errors, overshoot, settling time, current/temperature, repeatability, and direction-dependent errors. Trial speed/acceleration fields are not motor maxima; short strokes may never reach selected speed.
  4. **Offline feedback simulation**: inject known delay/jitter/quantization/noise, wrong polarity/scale, wrap at 0/4095, valid multi-turn motion, missing gaps above/below the unwrap bound, reset, stale samples, queue horizon and partial commitment, temporary load lag, permanent slip/stall, hard saturation, and infeasible deadlines. Check all V/A/J limits on total commands, continuous q/v/a at edits, no correction into immutable commands, bounded trim/integrator, no rest hunting, and no stale attack after a fault. Include both common and independent string events.
  5. **Fault injection on hardware at low energy**: disconnect one encoder/magnet, hold SDA low, reboot one node, interrupt transport, activate home unexpectedly, inject a driver alarm, starve the feeder in a controlled test, and use a safe artificial load. Check bounded stop behavior and latched reference loss. Do not deliberately jam a fast loaded finger or slip a belt near a person/string as a first test.
  6. **Close loop in stages**: monitor only; then limited correction at rest/released boundaries; then conservative in-motion trim with quantified spare authority; then loaded coupled travel; finally simultaneous two-string performance with recorded acoustic onsets. Tune each string with its actual gauge/tension/load; a string or tuning change can change loading and invalidates any assumption that the other string's press depth, speed limits, gains, or acoustic timing can simply be cloned. Recheck calibration and the affected commissioning gates after string/tuning or mechanical changes.
  7. **Music acceptance**: specify allowed attack error/jitter, inter-string skew, missed-note policy, fret-position error, release clearance, hold duration, and readiness dwell. Require every attacked note to pass measured readiness by its deadline and the complete performance to preserve the chosen score epoch. Record distribution and worst case, not only averages. Do not claim perfect accuracy, unlimited catch-up, or proven maximum speed from a passing simulation.
- Before applying a new faster profile, require all sensor/reference, queue, tracking, load, clearance, and deadline gates for the same calibration, spool geometry, shape/ramp, limits, and software/backend build. Keep failed runs and raw logs; disable automatic correction when measuring uncorrected loss, and report corrected and uncorrected results separately.

### Gaps

- Required acoustic synchronization tolerance, mechanical positional tolerance, allowable missed attacks, validated axis V/A/J envelope, adequate trim reserve, and physical response of any replacement driver remain unknown.
- No closed-loop driver was physically tested, priced, selected, or ordered. Its documented fast motor loop is an alternative architecture, not evidence that this robot will meet a particular tempo or error target.
