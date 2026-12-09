# FastAccelStepper diagnostic update

The current diagnostic uses installed FastAccelStepper 2.0.1 for hardware-generated pulses and its linear acceleration feature. The previous 8,000-pulses/s cap is removed from this diagnostic. Requests above 200,000 pulses/s are rejected rather than silently clamped. The normal song firmware remains unchanged; combined rope-following migration requires a coordinated planner, not independent moveTo calls. This diagnostic moves one axis at a time.

The terminal now reports REQUESTED speed, pulse frequency and elapsed duration. It does not claim that requested speed was reached. Short travel, acceleration and the acceleration ramp still affect achievable peak speed. The 80 ms ramp setting is converted to the library's linear-acceleration distance; it is not the former quintic/seven-phase profile.

Direction controls, powered holding between successful rounds, 200 mm winding/unwinding, error thresholds and STOP remain available. Upload the updated staged sketch once through Arduino IDE, then restart the terminal script. During movement FastAccelStepper's queued position can lead the emitted pulses; dynamic encoder error is therefore an estimate. Settled endpoint checks remain the acceptance measurement. Native diagnostic checks use an API double to test command/guard logic, not FastAccelStepper hardware timing. Actual library compatibility is checked by ESP32 compilation; physical high-speed performance remains untested.

The following original instructions include historical engine details superseded by this section.
# Interactive unloaded motor tests

This diagnostic replaces the running application temporarily. It never opens Preferences, saves limits to the board, runs the picking servo, or changes the normal song source. Restore normal firmware afterwards. Use the same partition scheme as your normal firmware; these scripts use ESP32 Dev Module/default partitions and no full erase.

## Upload through PowerShell

Open PowerShell in this project folder. Disconnect website USB and close Serial Monitor.

```powershell
.\tools\motor-test.ps1 Ports
.\tools\motor-test.ps1 Build
.\tools\motor-test.ps1 Upload -Port COM3
.\tools\motor-test.ps1 Run -Port COM3
```

Replace COM3 with the actual board port. Upload recompiles incrementally to ensure the uploaded binary matches the current diagnostic and shared engine. It does not upload the normal song application. Build only compiles; Run only opens the interactive terminal. If Windows blocks a downloaded script, review it and use `powershell -ExecutionPolicy Bypass -File .\tools\motor-test.ps1 Run -Port COM3` for that invocation.

Before replacing the normal firmware, record CURRENT Settings: mmPerRev, slidePPR, pressPPR, maxTravelMm, slideRev, pressRev, songRampMs. The diagnostic asks for these rather than assuming the old 20-tooth pulley or old spool. For rope-length press testing, enter the current spool diameter measured at the rope centre. Rope following remains disabled. Verify physical driver microstepping matches pulses/revolution; software cannot read it.

## Tolerance control

Choose **T** in the mode menu to change slider and press tolerances without restarting or reflashing. A tolerance change invalidates the home reference; slider tests home again. Updating from the original version requires one upload because that firmware rejected slider tolerances above 2 mm.

## Direction control

Setup asks independently for slideRev and pressRev, using the normal website's meanings. In the mode menu choose **D** to change either without upload. The change is session-only, logged, disables both drivers, and invalidates the home reference. Slide must home again. The press encoder's direction is detected automatically by a slow 20-degree wind/return probe; this is separate from motor electrical direction. Visually verify winding direction, since the encoder cannot identify which way pulls your rope.

If the slide initially moves away from home, press ESC immediately, change D, then retry. Do not wait for the bounded search to finish against the far mechanical stop. Keep a physical power cutoff accessible. Home has only one switch; the firmware cannot sense the far rail end. Configure real safe travel, and start where a slow search is safe.

## Slider

Provide enough slack for the entire rail, confirm SLACK, choose S. Press driver is disabled. Initial home search is slow and bounded. Five same-direction switch approaches measure reference repeatability. Excessive variation rejects the reference instead of labelling it a speed failure.

The carriage starts at 10 mm from the switch, travels to the selected far position (suggested 300 mm if safe), and returns to 10 mm. Thus a 300 mm far position gives 290 mm fast strokes; this deliberately reserves space for a slow switch measurement. Four return cycles run per round. A slow 5 mm/s approach then measures the actual switch trigger coordinate BEFORE resetting position. Error beyond your threshold fails and stops; no automatic correction hides it. Passing rounds re-reference for the next round, with each measured error retained in the file. Opposite-direction losses can cancel on a round trip; a home switch cannot prove continuous slide position or guarantee no steps were ever missed.

Choose V to increase speed 20% per accepted round while acceleration stays fixed, or A to increase acceleration 30% while speed stays fixed. Start a new test to change the other variable. After each successful round choose N (next), R (repeat), or F (finish). Each new round requires Y. Repetition helps establish repeatability; one pass is not a validated operating limit.

## Unloaded press

Choose P, provide free/slack rope and confirm FREE. Slide driver stays disabled. There is no fretting, plucking, or microphone measurement. A slow 20-degree probe verifies the encoder and establishes its sign before each round. This needs slack too. Choose M (default) to enter rope travel in millimetres, or D for shaft degrees. M asks for current spool diameter and defaults to 200 mm winding, followed by 200 mm unwinding, normally ten cycles. Conversion is angle = ropeMm * 360 / (pi * spoolDiameterMm). Shaft travel is bounded to 5–7200 degrees. The JSON records requested rope travel, spool diameter, and computed shaft angle. This estimates rope travel from constant effective diameter; multilayer winding changes that diameter, and the encoder measures shaft angle rather than rope travel. Provide slack for the selected full winding distance AND the initial 20-degree probe. It does not wind indefinitely. A 200 ms dwell checks the settled encoder error at BOTH endpoints of every cycle, catching a loss even if it would cancel later. Encoder communication/magnet failure or tracking error over 90 degrees aborts. No encoder corrections are made.

AS5600 angle is sampled about every 2 ms while active and unwrapped across full turns. Tracking peak includes real dynamic lag, sampling delay and encoder filtering; it is not itself proof of skipped steps. Settled error is the round acceptance check. The default 3.6 degrees is a provisional adjustable tolerance, not a universal minimum skipped-step size. Slider default is now 10 mm, adjustable from 0.05 to 20 mm. This is the accepted diagnostic error, not a claim of positioning accuracy; raw return errors remain logged. Results identify position discrepancy, not whether its cause was rotor steps, coupling slip, or mechanics.

## Limits and interpretation

The diagnostic builds with the SAME pulse_engine, motion_math and smooth_cruise sources as the normal firmware. Files are staged at build time, not maintained as divergent copies. It uses smooth cruise with your entered ramp duration. It deliberately retains the current engine ceiling of 8,000 pulses/second per axis, but bypasses the normal UI's 400 mm/s limit for measurement. Higher input values cannot bypass the pulse ceiling. Reports show requested speed, analytically calculated peak commanded speed, planned duration and wall-clock duration. Commanded peak is a trajectory calculation, not measured slide velocity. A shorter move or lower acceleration/ramp can prevent reaching requested speed. The present test does not establish FastAccelStepper's limits or increase the pulse-engine cap.

The slower 10 mm/s home staging and 5 mm/s switch checks are included in raw move logs. Do not confuse them with test-speed strokes. Round duration includes verification and dwell; it is NOT song preparation time.

ESC sends STOP during a command. Terminal disconnect/no heartbeat aborts within approximately four seconds; it is a fallback, not an emergency-stop replacement. Failure disables both drivers and invalidates slider home. Successful reference/round completion now KEEPS THE TESTED DRIVER ENABLED while waiting for user input. The other driver stays disabled. STOP, failure, configuration changes and normal terminal exit disable both. Do not manually push the carriage between rounds. The heartbeat timeout protects active commands; while idle the motor remains held until STOP, a mode/configuration change, or power-off. A forcibly killed terminal while idle may therefore leave holding current on. Loss of motor power can allow mechanical movement.

## Results and restoration

Every command and device event is appended to `work/motor-results/<timestamp>/events.jsonl`. `results.json` includes entered configuration, direction changes, all round requests and results. Completed rounds save automatically, including failures. If a terminal crashes before JSON summary updates, JSONL preserves already received events. Ctrl+C runs cleanup in normal PowerShell; forced process termination can skip cleanup, but the firmware heartbeat remains.

Send results.json (and preferably events.jsonl) for analysis. No automatic application of measured limits or 70% rule occurs. Unloaded results cannot certify loaded press performance, coordinated rope following, servo timing or musical sustain. Loaded repeated press/release and combined verification remain later website work.

Restore the normal application using the existing CLI:

```powershell
.\tools\guitar.ps1 Upload -Port COM3
```

Reconnect the website, Home, restore mechanical tension and Set neutral before playing. Persisted calibration is preserved by the diagnostic, but the physical mechanism may have moved.

## Developer verification

`tests/motor_diagnostic.ps1` runs the actual diagnostic sketch and shared pulse engine under deterministic native hardware stubs. Cases cover successful rounds, injected position loss, missing encoder, missing switch, heartbeat loss, operator STOP, invalid configuration, and both direction reversals. These tests are simulations; only the user-run hardware test measures this robot's limits.




## Hardware pulse position fix
The diagnostic now attaches two ESP32 pulse counters to the actual STEP outputs. These count emitted electrical pulses, not physical rotor movement. Encoder and home switch checks remain the physical references. Signed counter rollover is unwrapped and electrical direction changes preserve coordinate polarity. Stops are drained before new movement. The native API double deliberately reports a 6400-step queued lead; reference/round checks must remain independent of it.
Latest supplied press log: completed 864 deg/s at 2000 deg/s2 for ten 200 mm wind/return cycles on a 15.8 mm spool. The next 2600 deg/s2 round did not complete. These are unloaded observations, not established loaded limits. Slider maximum remains undetermined because earlier speed requests plateaued and home checks were unreliable.
