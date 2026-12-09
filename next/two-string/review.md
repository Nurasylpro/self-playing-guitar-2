# Independent adversarial review — two-string offline artifacts

Reviewed on 2026-12-03. Scope: the architecture report, the actual portable control source/tests, and the separate simulator and microphone inspector source/tests. This review owns only this record and `review-tests/`; implementation fixes were made by the artifact authors. No motor, encoder, board, real microphone, production firmware, user browser profile, or physical mechanism was exercised by this review.

## Result

Three concrete correctness defects were independently reproduced, sent to their authors, fixed, and retested. No unresolved high-severity defect remains within the reviewed offline contracts. Passing these tests establishes software/model behavior under supplied bounds and trusted evidence; it does not establish closed-loop stability, safe stopping, acoustic timing, or physical operating limits.

## Resolved correctness findings

### P1 — old aligned observations could certify a different current attack pose

The original readiness calculation compared the attack target with a 4 ms-old encoder observation, adding only timestamp uncertainty. It did not bound possible motion since that sample or require the current command-stream position to match the target. In the supplied synthetic fixture, a target of 10 mm and current released command pose of 10.1 mm still returned `attack_ready=true` for a 0.01 mm tolerance. Its historical emitted/sample comparison remained perfectly aligned.

The independent counterexample is [current-readiness.cpp](review-tests/current-readiness.cpp). The fixed [supervisor.cpp](control/supervisor.cpp) now adds `V_bound * sample_age` for current-pose readiness, requires a current stopped frontier at the target, and checks an explicit `SettledEvidence` certificate tied to the evaluation time, target/tolerance, finger state, reference generations and plan generation. The certificate remains trusted external evidence; the library does not infer a physical settling dwell from one sample. The retained harness supplies a fully populated valid current certificate, demonstrates `attack_ready: 1` for a valid fresh at-target control, then demonstrates `attack_ready: 0` independently for fresh off-target frontier, old off-target frontier, and old at-target frontier cases. Separate author regressions also cover seven certificate mismatches.

### P1 — relative encoder uncertainty omitted the error captured into the reference zero

At an exact physical reference, a true shaft angle of 89 degrees may read 90 degrees with a permitted +1 degree sensor error. Later a true 91-degree angle may also read 90 degrees with a permitted -1 degree error. The old tracker reported relative position 0 with uncertainty 1.04395 degrees, although the true relative movement was 2 degrees. This violated the advertised uncertainty bound without an I2C error, invalid magnet, wrap, or stale sample.

The independent counterexample is [reference-uncertainty.cpp](review-tests/reference-uncertainty.cpp). The fixed [as5600_tracker.cpp](control/as5600_tracker.cpp) retains uncertainty from the captured reference reading and its timestamp, adds the current reading uncertainty and physical-reference procedure uncertainty, and refuses reference establishment when the procedure bound is omitted/unknown. The reference certificate must apply at the captured sample's effective time/uncertainty interval, or while the mechanism is held through that interval; the later function-call time is only a freshness check. The counterexample now reports 2.08789 degrees of uncertainty, enclosing the possible true 2-degree movement. Re-referencing replaces the captured terms rather than accumulating the previous reference again.

### P2 — delayed microphone cleanup could overwrite a newer live capture state

With an intentionally deferred first `AudioContext.close()`, the sequence “enable capture 1; disable or fail capture 1; enable capture 2; finish the old close” published `off` or `error` over capture 2 even though its second track was still live. This made the displayed capture state dishonest. No real microphone was needed to demonstrate it.

The independent stub tests are [microphone-races.cjs](review-tests/microphone-races.cjs). The fixed [microphone.js](prototype/microphone.js) checks the operation generation again after awaited cleanup in disable, failure, and enable-error publication. Both independent races now pass; the author's included suite also retains equivalent regressions.

## Architecture and evidence consistency

The report correctly treats the known CP2102 boards as classic ESP32 development boards. Its proposed one-node-per-string topology puts each string's two fixed-address 0x36 encoders on separate I2C controllers and preserves local coupling. A single classic node is retained as a conditional alternative, not ruled out by an invented processor limit. Pin assignments remain conditional on exact PCB exposure and external circuitry. The report explicitly requires health/interlock logic that withdraws permission on power/reset/watchdog loss; an undriven GPIO is not accepted as health.

The report distinguishes motor-shaft observations from actual carriage, belt, rope, force and clearance measurements. Requested speed/acceleration settings remain unproven targets; the calculated 119.13 mm/s rope-following limit is not a measured maximum. No automatic 70% reduction is reintroduced. Immutable STEP commitments, irreversible picker motion and audible onset are separate frontiers. Recovery cannot rewrite committed actions or guarantee that an arbitrarily late fault suppresses both notes.

The control artifact is accurately limited to a tracker, emitted-command history, and externally supplied curve validator. Motion permission defaults off; faults and references default invalid; unknown uncertainty refuses permission. Bernstein derivative-control bounds cover each whole candidate segment and its correction, with q/v/a continuity at the exact immutable frontier. Clearance evidence, pressed-finger vetoes, generation guards and fixed deadline checks remain explicit. There is no candidate generator, motor I/O, ESP32 adapter, gain tuning, inter-node protocol implementation, or validated physical profile.

The website is a simulation with exactly two string resources, editable second-string tuning, explicit score/gate/rest/tempo handling and a disclosed 32-path beam search. Its search is not a proof of global optimality or of physical infeasibility. Runtime source inspection found no serial/MIDI transport, network calls, `eval`, or HTML insertion paths. Imported report data remains separate from the simulated score; absent optional observations remain null, and board command time is labelled separately from host acoustic estimates. Calibration is not imported as measured evidence. The inspector is separate, starts off, requests capture only on explicit enable, connects no input to speakers, and never verifies a dyad or synthesizes microphone observations. Its sample/window and clipping counts explicitly disclose overlap.

An accessibility consistency issue was also raised: CSS `scroll-behavior` alone did not reduce the canvas animation. The final prototype adds an explicit static overview and selects it for `prefers-reduced-motion`; notes/timelines keep fixed positions while a playhead advances. The independent [reduced-motion.cjs](review-tests/reduced-motion.cjs) mounts the real unmodified application with the media preference set, records actual canvas rectangle calls, seeks to 3 seconds, and confirms note/timeline coordinates stay fixed. Its positive instrumentation control switches back to falling notes and confirms seeking changes those coordinates. It accesses no device. The report's 60 BPM commissioning outline and prototype's documented 48 BPM original demo are illustrative variants, not physical performance claims.

## Independent verification

All commands below were run from the local workspace. C++ compilation used C++17 with `-Wall -Wextra -Wpedantic -Werror -O2` and static compiler runtime linkage. No ESP32 firmware compilation or flashing was performed.

```powershell
& 'C:\Users\nuamy\Documents\Codex\2026-12-01\i-want-you-to-write-code\work\two-string\control\test.ps1'
```

Result: **37 passed, 0 failed**, including 500 seeded polynomial cases checked against interior positions and finite-difference derivative samples. This is conservative model-contract coverage, not plant qualification.

```powershell
& 'C:\Users\nuamy\Documents\Codex\2026-12-01\i-want-you-to-write-code\work\two-string\review-tests\test-review.ps1'
```

Result: **2 C++ adversarial executables passed; 3 Node adversarial checks passed, 0 failed** (two microphone races and reduced-motion coordinates). The runner compiles its own retained counterexamples into ignored `review-tests/.build/`.

```powershell
Set-Location -LiteralPath 'C:\Users\nuamy\Documents\Codex\2026-12-01\i-want-you-to-write-code\work\two-string\prototype'
node --test tests/*.test.cjs ../review-tests/*.cjs
```

Result: **32 passed, 0 failed**: 29 included artifact tests, two independently retained microphone race tests, and one independent reduced-motion check. The included artifact suite also retains equivalent cleanup-race regressions. A separate run before the independent reduced-motion check confirmed 31 passed, 0 failed.

The artifact author's isolated Edge smoke run produced real browser screenshots with device APIs stubbed. This reviewer independently inspected the final `simulator-score.png` and `simulator-mobile.png`: the simulation/uncalibrated status was visible; the shown mobile layout fit its viewport; the score and separate string lanes were legible. This reviewer did not claim to have independently launched that browser run, accessed a user profile, or captured a real microphone.

## Remaining physical acceptance gates

Measure the actual boards and pins, passive reset/power interlock states, driver interfaces, supply behavior and physical stop/hold/disable policy. Establish sensor/filter/timestamp and reference-procedure uncertainty, valid gap bounds, queue/peripheral commitment, actual emitted STEP history, and cross-node clock/health propagation. Independently measure carriage accuracy and clearance throughout travel, since shaft agreement cannot detect downstream slip. Commission loaded speed/acceleration/jerk and correction authority with real motors, strings, tuning and gauge. Validate actual release/press/settle/pick timing, acoustic onset/skew, damping and dropout/rejoin behavior. Test real microphone permissions/device state/input independently; no acoustic or dyad-verification result is established here.

Preservation of the production Desktop tree and its source hashes is being verified separately by the coordinator; this review made no production edits and does not substitute an independent hash audit for that work.
