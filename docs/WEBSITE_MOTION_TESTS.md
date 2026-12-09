# Website movement tests

Open guitar_control.html -> Movement tests after uploading the MAIN guitar_robot sketch. Keep motion_tests.js beside the HTML. PowerShell and the separate motor_diagnostic firmware are not used here.

## Test limits

The starting fields are the last completed separate-test values: slide 1000 mm/s, 5712.2 mm/s2; press shaft 864 deg/s, 2000 deg/s2. There is NO automatic 70% reduction. Edit the four fields or use Test speeds +20% / Test acceleration +30%; those buttons change fields only. The page calculates the compatible slider cap from the chosen shaft limit and your saved geometry. Increasing a non-limiting axis alone may not shorten a move.

Tests use the same saved movement shape and ramp time as songs. A short stroke can finish without reaching its selected speed. Home/Set neutral and valid saved positions for frets 1, 5 and 12 are required; loaded testing also needs positive saved press depths (or the saved default). The picking servo may be off. Neither test opens or reads the microphone, and neither issues PLUCK.

## Test 1: slider and spool together

The finger is released first. A slow Home with rope following establishes the origin. One round goes 1 -> 5 -> 12 -> 5 -> 1 using coordinated motion. Additional rounds are selectable. The spool encoder is sampled by firmware; results show peak difference, settled difference, and board-measured motion duration for each hop. A final slow Home measures slider return error at the switch release edge BEFORE coordinates are reset. The home-return tolerance defaults to 2 mm and is editable. A round-trip reference can miss losses that cancel and does not continuously measure slider position. Watch the real mechanism too.

## Test 2: loaded pressing

The carriage goes to fret 1 with the finger released, presses to that fret's saved depth and releases, normally three cycles. It repeats at frets 5 and 12. A selectable hold (default 150 ms) allows the settled encoder check after each action. There is no strumming or pitch test. The default settled encoder tolerance is 3.6 degrees; existing board stop guards remain active. Peak difference includes sensor sampling lag and is not itself proof of skipped steps.

## Review and Apply

Temporary test values live in RAM. At success, failure, Stop or browser cancellation, the previous applied limits are restored. A four-second firmware STATE-heartbeat timeout stops and restores a trial if the browser disappears. Encoder communication loss also stops and restores. Motors keep their normal holding behaviour. If a reference was invalidated by a fault, inspect the mechanism and establish Home/neutral before further movement.

Apply is available after BOTH tests pass with the SAME limits, calibration, movement shape and ramp. It saves the candidate limits to ESP32 storage and sets songSpeedPct=100. No automatic percentage cut, microphone tuning or per-note speed stretch is added. Normal song scheduling, acceleration/braking, settling and preparation constraints still apply. Existing fret positions/depths, geometry and picking endpoints are preserved. A new Set neutral clears board test approvals; changed calibration or shape/ramp invalidates them too.

Download results exports every attempted run (including failures), the last result, passed runs, geometry, chosen limits, board motion times/errors, options and applied profile. Apply after an acknowledged save but failed readback may need reconnection/readback; do not infer the board's settings from an old cached page.

## Implementation and checks

motion_tests.js subclasses the existing serial Runner without a microphone object. Its requests are acknowledged, movements checked at their endpoints, and errors/aborts handled with an independent cleanup request. Other tests and manual movement cannot take ownership while it runs. General STATE polling pauses during the runner to avoid competing with test polls. Hidden/closed pages cancel.

motion_trial.h implements MOTIONBEGIN 1/2, MOTIONSET key value, MOTIONRESET, MOTIONEND 0/1 and MOTIONAPPLY. Temporary values never call saveParam. Successful ends retain one candidate profile and a two-test mask; Apply checks both mask and a calibration/shape/ramp fingerprint. Trial statistics are gathered by the main loop, not inferred from browser timing. Idle encoder auto-correction is suspended during a trial so it cannot hide errors. Existing motion/encoder safeguards still run.

Tests run the actual firmware/controller and actual browser runner together through a deterministic native serial bridge. They check both sequences, no PLUCK/microphone dependency, unchanged settings after a run, guarded explicit Apply, failure/Stop/watchdog restoration and stale/mismatched profile rejection. Existing combined driver, song, calibration and microphone browser checks are retained. These simulations and ESP32 compilation do not establish physical maximum speed; the assembled robot is the test subject.
