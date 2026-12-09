# Motion integration repair and 70% profile

This repair keeps the existing calibration, song scheduler, microphone processing and user controls. It changes the FastAccelStepper adapter, completed reply snapshots, and the movement profile.

## Reproduced software failures

- Repeated complete FRETS replies grew the displayed list: a browser regression got 26 rows instead of 12 after two additional replies. FEND had published the accumulating array without clearing it. Completed CEND/FEND/GEND replies now publish independent, bounded snapshots; fret rows are unique and sorted by fret number. No board calibration was duplicated or erased.
- The actual main pulse adapter returned a trajectory fault on a 20-step movement when the finite-queue model inserted the ESP32 driver's normal direction-change pauses. FasTimed rejects an injected pause because it changes the shared timeline. Direction is now a physical GPIO setting made only while BOTH hardware peripherals are idle, with setup time before STEP. FastAccelStepper uses its supported STEP-only mode and positive local counts; emitted hardware pulses still determine global signed positions. Both motors continue to share waypoint durations.
- A 25,313-tick movement could stall at 25,310: the last three ticks were shorter than the minimum hardware command. The adapter now distributes the remainder across all waypoints so there is no invalid tiny tail.
- Completion now waits for both peripheral pipelines to stop, not just the software queues to become empty. The tests deliberately keep a pipeline busy after its software ring empties.

The generic motion fault now includes its specific cause (for example queue underrun or rejected waypoint). Real queue starvation and unexpected home activation still stop movement; the repair does not suppress those faults.

## 70% profile

Both the requested speed limits AND acceleration limits are multiplied by 0.7 relative to the last combined-test profile:

| Setting | Value |
|---|---:|
| slideSpeed | 700 mm/s |
| slideAccel | 3998.54 mm/s² |
| pressSpeed | 604.8 deg/s |
| pressAccel | 1400 deg/s² |
| followSpeed | 5600 deg/s |
| followAccel | 31500 deg/s² |
| songSpeedPct | 100% |

The follow limits are reduced trial values, not measured physical maxima. TESTPROFILE / the Settings button applies this profile to saved board settings while idle. Existing saved values survive upload, so the button must be pressed once. No fret positions, depths, trims, spool geometry, or servo endpoints are changed. The song scheduler uses the reduced limits to plan preparation; microphone data remains diagnostic.

## Checks and their limits

Run tests/main_motion.ps1 with the installed C++ compiler. It runs the actual FasTimed library, the actual main pulse adapter, and the actual controller against finite 32-entry queue and GPIO/I2C/storage doubles. Model time advances between calls (rather than buffering an entire move first). Cases cover both movement shapes, all electrical direction flag combinations, unequal axis distances, short/long/reversing moves, emitted-pulse totals, pipeline completion, genuine starvation, stop/recovery, unexpected home switch, the 70% profile, unchanged calibration, Home/neutral, fret movement, press/release and Twinkle / Happy Birthday at requested 120 BPM. Tests verify scheduler behaviour, not real acoustic output.

The SimPort test helper retains the upstream 64-command backing array (32 entries are used by the backend double). Its added elapse() method emits each pulse once; the upstream partial-drain helper can count a partly consumed entry more than once and is not used. The controller checks use the real library's timed planner, not a replacement planner.

Browser checks cover repeated serial snapshots, initialization, Start/Continue, microphone acquisition/cancellation, timing monitor, and press-default Apply/calibration protection. ESP32 compilation checks the installed FastAccelStepper 2.0.1 and toolchain. These are software checks. A new physical run is still needed to confirm the assembled machine.
