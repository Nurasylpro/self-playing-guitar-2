# Self-playing guitar — software reference

## How to use this reference

Reviewed on **December 2, 2026**, for `C:\Users\nuamy\Desktop\self playing guitar 2`. This is a reference to the existing implementation, not a claim that the real guitar or microphone has passed a hardware test. Firmware/web behavior was left unchanged during this review; the additions are documentation, source indexes, and a command-line build/upload helper.

Read one topic at a time during lessons. Start with the file map, then follow one button or one measurement through the named functions. The adjacent `SOURCE_INDEX.md` gives absolute file locations and line numbers; `SOURCE_REVIEW.json` records source hashes so later explanations can reuse this review and revisit only changed code. An index is navigation information, not an automatic proof of correctness.

Four evidence categories are used here: **code fact** (what the source does), **simulation result** (what an artificial test established), **model estimate** (a prediction from configured limits), and **unverified hardware behavior** (something still requiring a real measurement).

The most important distinction: microphone samples and encoder readings are measurements; detected pitch, sound-onset matching, servo completion, and sustainable BPM involve estimates. None of the latter becomes physically certain because the interface displays a precise number.

## Source snapshot and file map

The production software has ten firmware files and four browser files. Tests are separate and are not loaded by the normal control page.

| File | Runs where | Responsibility and important entry points |
|---|---|---|
| `guitar_robot.ino` | ESP32 | Arduino entry points: `setup()` calls `guitarSetup()`, `loop()` calls `guitarLoop()` |
| `controller.h` | ESP32 | Declares those two controller entry points |
| `controller.cpp` | ESP32 | Settings, storage, coordinates, movement queue, homing, neutral, encoder, command parsing, status |
| `song_player.h` | ESP32 | Included inside the controller namespace; timing plan, song states, position checks, encoder guard |
| `songs.h` | ESP32 | Fifteen compiled song definitions; `Note` and `SongInfo` structures |
| `pulse_engine.h` | ESP32 | Pulse API, pins, snapshots, trigger modes |
| `pulse_engine.cpp` | ESP32 | Hardware timer, synchronized STEP pulses, direction, endstop triggers |
| `motion_math.h` | ESP32 | Original quintic progress, fixed-point positions, duration/velocity/acceleration limits |
| `smooth_cruise.h` | ESP32 | Seven-phase smooth-cruise trajectory construction and integer evaluation |
| `pick_servo.h` | ESP32 | `PickServo`: PWM endpoints, direct plucks, manual glide, estimated busy time |
| `guitar_control.html` | Browser | Layout plus inline JavaScript: USB connection, `tx`, `onLine`, settings and manual controls |
| `fret_test.js` | Browser | `Microphone`, `detectPitch`, `assess`, `OnsetDetector`, shared request `Runner`, guided fret test |
| `song_monitor.js` | Browser | Song listening session, board/browser clock alignment, onset matching, reports |
| `press_defaults.js` | Browser | Estimated press curve, first-fret reference capture, preview, explicit confirmed saves |

For exact absolute links, use `SOURCE_INDEX.md`; all firmware files are under `C:\Users\nuamy\Desktop\self playing guitar 2\firmware\guitar_robot`, and browser files under `C:\Users\nuamy\Desktop\self playing guitar 2\web`.

Browser dependencies are built-in Web Serial, Media Capture, Web Audio, timers, and standard JavaScript. There is no downloaded pitch-detection package, CDN dependency, React app, server, or cloud audio service in the current page. Pitch estimation is custom YIN-style code. Firmware uses Arduino-ESP32's built-in Arduino/timer/PWM, Preferences, and Wire APIs, not an external stepper-motion library or driver UART library.

## Startup and software ownership

The browser loads the three neighboring JavaScript files, then runs the page's inline script. Each module exposes an object on `globalThis`; the page calls its `attach()` to connect HTML controls to that module. The main page supplies callbacks such as `send`, `getState`, `getConfig`, and `getFrets`. A callback is a function passed to another piece of code for it to call later.

Firmware startup opens serial at 115200 baud, sets a 4096-byte transmit buffer, loads saved settings, initializes the pulse timer, and starts I2C on SDA 21/SCL 22 at 400 kHz with a configured 2 ms bus timeout. It initializes the pick servo, enables available motors/servo, reads the encoder, then emits `READY`. Startup can move the pick to its saved initial endpoint; opening the serial port may also reset the board. Home and neutral are session references and must be established before ordinary movement.

Each main loop processes serial, queued motion, homing, encoder/guard work approximately every 4 ms, neutral calibration, song progression, released-position correction, and servo updates. The step timer runs separately every 50 microseconds. A microsecond is one millionth of a second; the timer period is 0.05 ms. Browser work does not generate individual motor pulses.

Song playback is owned by the ESP32 after `PLAY`. The guided fret test is owned by the browser: its Runner requests individual movement/press/pluck operations and waits for completion. These are different control flows even though they share the same firmware movement commands.

## Browser commands and ESP32 replies

The page's `connect()` asks the browser to select a USB serial port, opens it, creates text reader/writer streams, starts `readLoop()`, and requests settings/tables. Normal status polling sends `STATE` every 400 ms. `tx()` writes a command plus a newline. Its operation-owner check blocks competing movement/saving commands during a microphone test or calibration batch; Stop and motor-off remain available.

The firmware's `serialTick()` reads at most 96 bytes per main-loop pass. It assembles a line in a 128-byte buffer, discards oversized lines, and calls `handle()`. `handle()` validates arguments and dispatches commands. An `OK` usually means accepted or saved; movement completion still requires a later state check. Acknowledgement and completion are separate concepts.

The browser's `onLine()` recognizes reply prefixes, updates its copies of state/settings/frets, updates the page, then passes the line to each module. Shared `Runner.request()` keeps one expected reply pending, with cancellation and a default 4-second timeout. `waitIdle()` repeatedly requests state and checks the final coordinates/depth. Promises represent results that will arrive later; `await` pauses that operation until its promise settles, while other browser events can continue.

| Commands | Meaning |
|---|---|
| `PING`, `STATE`, `CFG`, `FRETS`, `SONGS` | Read-only connection/state/settings/table queries |
| `SET key value` | Persist one validated setting while idle |
| `EN motor state`, `ENALL state` | Enable/disable motors; also stop current work |
| `HOME`, `FARLIMIT` | Establish home; save current slide coordinate as travel limit |
| `GOTO mm`, `JOG 0 mm` | Queue a released carriage move |
| `FRET n` | Move to a saved fret with the finger released |
| `FRET n depth` | Queue release, carriage travel, then the requested press in one accepted transaction |
| `FRET 0`, `PRESS 0` | Release without carriage travel |
| `PRESS 1`, `PRESS 2`, `TOUCH`, `PRESSTO deg` | Saved-fret/default press, Touch, or explicit additional depth |
| `WIND mm` | Adjust tension reference, distinct from additional-depth adjustment |
| `NEUTRAL` | Establish released, taut-rope/encoder reference; may run a direction test |
| `SAVEFRET n`, `SETFRETMM n [mm]` | Capture, set, or clear saved carriage position |
| `FPRESS n [deg]` | Save a fret depth; omitted depth clears its override to firmware's uniform fallback |
| `CAP pressDeg`, `CAP touchDeg` | Save the current additional depth as a default setting |
| `PICKPOS 1/2`, `PLUCK [FAST]` | Save servo endpoint or request a pluck |
| `PLAN n [bpm]`, `PLAY n [bpm]` | Calculate a timing plan; start a song |
| `SYNC`, `STOP` | Board-clock query; cancel ongoing activity |

Replies: `S` contains JSON state; `C/CEND`, `F/FEND`, and `G/GEND` delimit tables. `R` is a song plan; `N` a pluck command with scheduled/actual times, encoder peak, intervals, and hold target. `T` gives phase transitions. `E` gives encoder warning/recovery events. `DFENC` captures position-fault details before invalidation; `DFAULT` marks the stop; `DONE` marks song completion. `FIX` announces ordinary small idle correction. Error replies start with `ERR`.

## Motion, rope coordinates, and manual calibration

The controller distinguishes carriage position, the spool baseline needed for rope following, and additional press depth. Its core equation is:

`shaftDegrees = -slideMm * 360/(pi*spoolDiameterMm) * ropeFollowPct/100 + ropeTrimAt(slideMm) + additionalPressDegrees`

`ropeSteps()` converts this angle to motor pulses. `offsetDeg()` subtracts the released baseline from counted shaft position. `pressAt(fret)` selects a saved per-fret depth or the uniform `pressDeg` fallback. Carriage position is derived from sent steps, not measured by an independent carriage encoder.

`planGoto()` first adds a full release, then travel segments split at saved rope-trim points. Both motors use the same progress within each segment. A press, if requested, follows carriage travel. `enqueue()` rejects queue overflow; capacity is 40 moves. `motionTick()` consumes the queue and starts the next pulse plan. Zero-distance moves are discarded.

Manual and home movements use the original quintic curve: position is a smooth polynomial with zero endpoint speed and acceleration. Songs can use smooth cruise: jerk-limited acceleration ramps, optional cruise, and smooth deceleration. Jerk means the rate at which acceleration changes. Durations constrain both axes, including all rope-follow shaft travel, configured velocity/acceleration, an 8000-pulse/s cap, and a 30 ms minimum nonzero move. Song 2x requests 2x base velocity and 4x base acceleration, bounded by absolute configuration caps. This scaling is a software request, not a tested torque capability.

The pulse ISR uses integer/fixed-point progress, sends at most one pulse per axis per timer callback, and never bursts pulses to catch up. ISR means an interrupt service routine: a short function invoked by hardware timing. It checks relevant home-switch triggers and uses a critical section to share positions safely with main-loop code. Missed callbacks can lengthen physical movement; main-loop lateness protection then matters.

Home seeks the active-low switch within bounded travel, debounces it, leaves it, and backs away to establish zero. Neutral can command a 20-degree out-and-back encoder direction test with waits and return checks. Global Wind/Unwind uses a special tension move that restores counted coordinates and adjusts the encoder reference after completion; the Press-per-fret card instead uses `PRESSTO` to change saved additional depth. Confusing those two kinds of winding changes the meaning of calibration.

Persistent storage: namespace `guitar` holds float settings; `fretmm` holds positions; `fdepth` holds press depths; `trim` holds legacy rope adjustments. Old `frets` step coordinates are migrated only if no modern position keys exist. Stored NaN values are clear markers, preventing deleted positions from returning through legacy migration. References such as home/neutral are not a substitute for real session setup.

## Song planning and playback

`songs.h` stores `{fret, beats, optionalGate, optionalGapBeats}` entries. Fret is a semitone offset from the open string; song comments using C/D/E describe relative arrangements, not a promise that an E4 string becomes C. Existing riffs include approximate arrangements. This is compiled score data, not automatic MIDI/audio transcription.

`cmdPlay()` validates references, selected song, positions, encoder availability, and requested tempo (10–600 BPM). `prepareSchedule()` calls `calculateTempo()` and `buildIntervals()`. A written interval is `(beats + gapBeats) * 60000/BPM`. The planner budgets hold, servo completion, release, rope-follow travel, press, and settle. Preparation adds 15% margin plus 25 ms overhead. It can use a run of open notes to pre-position the carriage. These are configured-motion estimates, not measured completion times from the microphone.

Strict rhythm selects the lower of requested BPM and the calculated ceiling. Adaptive spacing preserves the base BPM but extends intervals that cannot fit. A base of 120 with added gaps is not continuous 120 BPM performance. One short pickup can constrain an entire strict song. There is no universal hardware BPM maximum derivable from input range 10–600.

The song state machine is a list of modes with rules for moving between them:

| State | Action or condition |
|---|---|
| `SG_IDLE` | No song active |
| `SG_WAIT` | Hold/wait until preparation should begin and the pick is finished |
| `SG_MOVE` | Complete release, wait 12 ms, verify released shaft position |
| `SG_SLIDE` | Wait for carriage travel to finish while rope follows |
| `SG_PRESS_WAIT` | Wait before applying an otherwise unnecessarily early press |
| `SG_PRESS` | Complete the saved press stroke |
| `SG_SETTLE` | Wait configured settle time and verify pressed position |
| `SG_READY` | Wait for the absolute deadline and issue the pluck command |
| `SG_END` | Wait for final hold target |
| `SG_RELEASE` | Complete final release and scheduled ending |

The first prepared note sets a clock origin 300 ms ahead. Subsequent deadlines add planned intervals to that same origin, retaining fractional milliseconds to avoid per-note rounding drift. An unplanned deadline miss over 25 ms stops playback. Connected same-fret repeats stay pressed; detached repeats release/re-press. Hold percentage is a target: changed frets can require earlier release. A raised fret is not an acoustic damper and does not guarantee silence.

`PickServo.moveFullSpeed()` immediately writes the saved target pulse width. Its `isRunning()` uses an estimated busy duration, `angle * 0.19/60 + 0.04 seconds`, not measured servo feedback. A commanded endpoint, completed estimate, actual string contact, and microphone-detected sound are four different events. Stop during a direct swing removes PWM because the program cannot measure the servo's intermediate angle.

## Encoder measurement, correction, and stops

The code reads AS5600 angle registers over I2C and unwraps successive single-turn measurements into a cumulative angle. Unwrapping assumes less than half a turn between valid observations; read failure invalidates the reference. The reported error is `countedCommandDegrees - measuredEncoderDegrees`, with direction and neutral accounted for. Precision of displayed decimals does not establish absolute sensor accuracy, correct alignment, or independent measurement of a slipping spool/finger.

Firmware checks approximately every 4 ms. Warning bands are 10/20/30 degrees; recovery below 8 emits `E 0`. During active/queued song movement, defaults are 60 degrees continuously exceeded for 100 ms; 90 degrees for 20 ms is the moving emergency stop. Stationary song error of 20 degrees for 20 ms stops. Outside song movement, the general 30-degree/20 ms stop remains. Separate position gates can stop immediately at their stage checks: released error at least 10 before travel, or pressed error at least 20 before plucking. Raising a moving limit does not remove those gates.

There is no encoder-driven correction inside a song. `encFixTick()` only corrects a released, idle shaft with valid reference and motor enabled: error above 0.5 but below 10 degrees, 200 ms spacing, at most three attempts. A position fault stops activity and invalidates neutral/encoder references; it does not automatically resume or silently reset the error to zero. The stopped-angle snapshot is captured first in `DFENC` and retained in state.

Known software behavior and physical cause are separate. Tests establish which injected errors stop or recover. They cannot identify whether the user's 57.1-degree event came from transient load, missed steps, encoder data/reference error, or mechanics. At a 15.8 mm spool, 57.1 degrees corresponds to about 7.87 mm of rope, but that conversion alone does not locate the cause.

## Microphone permission, samples, and filtering

**The control page, not the chat assistant or ESP32, requests microphone access.** `Microphone.enable()` calls the built-in browser API `navigator.mediaDevices.getUserMedia()`. API means a ready-made interface supplied by the browser. It requests audio only, one channel, and the selected exact device ID when supplied; otherwise the system default input is requested. The device dropdown is populated after permission and attempts to show the actual device ID returned by the track.

The request asks for echo cancellation, noise suppression, and automatic gain control to be off. It does not record whether every requested option was actually honored; operating-system or microphone processing may remain. There is no dedicated 50/60 Hz hum-removal filter or guitar/noise classifier in the current code.

After permission, an `AudioContext` is created/resumed. A microphone source connects to an `AnalyserNode`. The analyser returns recent time-domain sound samples: numbers representing the changing audio waveform. No node is connected to speaker output, so enabling the mic does not let you hear yourself. There is no `MediaRecorder`, recording playback, or audio-upload request in these browser files. The Web Audio specification describes these analysis facilities: [W3C Web Audio](https://www.w3.org/TR/webaudio/#AnalyserNode).

The main sample array has 8192 values. At 48,000 samples/second it covers about 171 ms. A **frame in this code** is one analysis object, roughly `{t, hz, confidence, rms, clip}`, created from that recent sample window. The fret panel requests an update about every 70 ms; song monitoring about every 20 ms. Windows overlap, so ten frames do not mean ten separate nonoverlapping recordings. A frame count proves the callback ran and stored objects, not that the correct microphone heard the guitar, that samples changed, or that pitch was correct.

Song monitoring also reads 2048-sample windows for level changes, subdivided into 256-sample chunks. At 48 kHz those are about 42.7 and 5.3 ms. Browser timers and timestamps do not provide calibrated microphone input latency.

`ready` checks that a stream exists, the audio context is running, and a track is live. It does not establish a nonmuted, nonzero guitar signal. The Song input meter is derived from measured sample energy, not random animation. Its `Input -50 dBFS` label is an audio level relative to digital full scale, **not a 50 Hz frequency**. Higher levels are less negative, for example -20 dBFS. The Fret-test live label can display an estimated frequency in Hz instead; the units and panel must be distinguished.

Capture is local in this implementation. No tests using the user's real microphone have established correct device selection or recording quality. A later diagnostic should show selected device, actual track settings, sample rate, changing raw input, silence/mute response, and an explicit short recording/playback test.

## Pitch detection and fret testing

`detectPitch()` is a custom YIN-style estimator, not a third-party library and not a direct frequency reading supplied by the microphone. It removes the waveform mean, calculates level and clipping, averages short blocks to reduce sample count, and searches repeating periods over roughly 45–2000 Hz. It uses a normalized difference score, candidate minima, and interpolation to estimate frequency. The expected fret pitch is not supplied to that function, so it does not force its answer to the target.

Raw detection rejects level below RMS 0.001 and unsuitable periodicity. Confidence is a score derived from the repeating-pattern calculation; it is not a probability that the sound was the guitar. DC-mean removal does not remove 50 Hz hum. Simple block averaging is not room-noise separation. Stable low-frequency interference can satisfy a periodicity test; a wrong-period estimate can also occur on real complex sound. The source has no fallback generating random live pitches or substituting expected Hz when input fails.

**Confirmed limitation: the live Fret-test label displays any non-null raw pitch estimate.** It does not apply the stronger background, multi-frame, and stability checks used for a completed test. Therefore a live 50 Hz label may be a wrong or irrelevant interpretation of real input. It is not proof of a correctly captured string. No raw recording has been inspected to determine the user's particular cause.

For a final result, `assess()` requires at least five usable frames, confidence at least 0.85, level at least the larger of 0.003 and 2.5x measured background, and acceptable clipping. It combines pitch estimates with a log-frequency median and checks stability: at least 70% within 25 cents and an 80%-central spread no more than 40 cents. A cent is one hundredth of a semitone. Default pitch-pass tolerance is 20 cents. Results include NO CLEAR NOTE, MIC CLIPPING, UNSTABLE, PASS, SHARP, FLAT, and WRONG OCTAVE.

The guided test uses E4 = 329.6276 Hz as the open reference and `openHz * 2^(fret/12)` for targets: fret 1 about 349.228 Hz, fret 12 about 659.255 Hz. A remembered figure of 340 Hz is not either exact target. These expected numbers are mathematical constants; seeing an expected number is not evidence that the mic measured it.

`Runner.run()` validates USB/settings/references/positions, then for each fret: requests released travel; waits for completion and a released correction interval; applies its saved depth; waits/settles; samples 280 ms of background; plucks; waits at least 220 ms and the estimated swing plus 200 ms; collects the configured listening interval (default 1.2 s); assesses pitch; releases; waits indefinitely for Continue. The post-pluck delay avoids attack/servo transients but can also lose useful early sound on a short/weak note. This tradeoff needs real recordings to evaluate.

The guided test never writes calibration. Encoder measurements are logged separately from pitch. A pitch pass does not assess buzzing, loudness, tone quality, or whether the detected periodic sound came from the intended instrument. Stop, disconnect, restart, page hiding, and failed requests cancel the test.

## Song microphone timing and its limits

`Monitor` reuses the microphone and request Runner. `start()` reads configuration/state, estimates board/browser clock offset using five SYNC round trips and the best half-round-trip uncertainty, collects 500 ms of background, asks for PLAN, then PLAY. It polls state about every 200 ms and records note/phase/encoder/fault messages.

`OnsetDetector` looks for a sufficiently sharp increase in audio energy above an adaptive level floor, with at least 70 ms between accepted events. Onset means an estimated sound-start time. It cannot distinguish a pick sound from a servo click, tap, voice, or other loud event by instrument identity. A recorded pitch alongside a frame is not used as a song-note correctness check.

`analyse()` tests possible shared command-to-sound lags from the beginning of the run, matches events in order without reuse, then refines the lag using median matched delays. It searches plausible delays up to about 800 ms and windows based on note spacing. This accommodates input/servo delay longer than a fast note interval, but the matching remains a heuristic. The baseline is estimated from the same run; constant delay is removed from the extra-delay column. A successful match count is not independent proof that every musical onset was identified correctly.

Board lateness is board actual pluck-command time minus its planned deadline. Ready margin measures preparation lead time. Planned gap is adaptive interval extension. Hold is a commanded release-start target. Sound delay includes servo travel plus microphone/browser latency. Sound variation is relative to the run's median. Encoder peak includes recorded samples/events/fault snapshots. ON TIME uses board lateness no greater than 5 ms and matched sound variation no greater than 50 ms; ON PLAN / ADDED GAP additionally marks an extended interval.

Frame summaries are capped at 50,000 and onsets/encoder samples at 10,000 each, with truncation flags. JSON retains settings, phases, synchronization uncertainty, recovery events, and fault snapshot. Raw audio is not saved. A busy browser or slow USB reply can disturb collection; a pending request that runs into the next 200 ms state request can cancel the session. Data collection has failure paths independently of the board's own song clock.

## Press-default estimation and saving

`profile()` linearly interpolates additional rope length in fret number between the saved first-fret reference and the editable fret-12 estimate. It converts using configured spool diameter and rounds to 0.1 degrees. The initial 6.9 mm reduction comes from the user's approximate 35.7 mm first reference and photo endpoint 28.8 mm. Intermediate photo readings are comparison data; the code does not fit a physical model to all of them.

`Calibrator.captureFirst()` requires idle position at fret 1 with positive press offset. It sends CAP pressDeg, reads the settings, saves fret 1, then reads frets. `calculate()` checks reference consistency and all positions, produces a preview, and records a settings/fret signature. It changes no board values. `apply()` re-reads settings/frets, refuses a stale preview, writes selected depths one at a time with acknowledgement, then verifies readback. It never requests a motor move. The UI's Use default copies one calculated value with FPRESS; it no longer means clearing to the uniform firmware fallback.

This batch is not atomic: earlier saves remain if a later request fails. The report tracks confirmed saves and an unconfirmed in-flight fret, with previous values in the plan. Manual corrections at other frets persist until another explicit Apply overwrites them. The total-reduction preference is stored in browser local storage when available; actual depths persist on the board. Downloaded calibration data includes current measurements and motor/profile settings. Later real data can refine the estimate, but no automatic learning from photos/microphone occurs.

## Tests and verification boundaries

`tests/verify.ps1` runs the actual C++ controller/pulse code against deterministic hardware/storage stubs, separate trajectory/servo checks, browser-script tests, and optionally an ESP32 compile. It never uploads. The 24 controller cases cover old/new storage, home faults, invalid commands, coordinated movement, calibration, Stop, encoder failures, queue/travel/directions, servo mode, all songs, adaptive/strict timing, articulation/fractional beats, deadline stops, and the four moving-error cases.

Native simulation advances a 50-microsecond timer and services the main loop every 500 microseconds. Fake physical positions usually follow pulses perfectly; tests deliberately inject encoder bias, dropped press motion, switch faults, or communication loss. This verifies software behavior under specified conditions, not real torque, friction, supply quality, CPU interrupt timing, I2C interference, or load-dependent sensor behavior.

Trajectory tests sample 532,445 original-profile points and 1,308,382 smooth-cruise ticks in the recorded passing suite. Servo tests inspect commanded PWM and estimated busy state. Pitch tests use 156 synthetic guitar-like tones and noise/silence/edge cases. Browser tests use a small DOM and fake USB/microphone, not a real browser input device. The new CLI wrapper test uses a mock CLI and no serial hardware; it checks explicit port selection, build/upload separation, source/binary freshness, disabled full erase, and failed-build refusal.

Synthetic audio exists in test files only. It is not connected to the production page. Passing synthetic tests does not establish that the user's microphone captured the string or that the real detector never makes octave/subharmonic errors.

Current review-run results and command-line build timings are recorded in the validation note at the end. Physical upload and microphone capture remain unverified unless separately stated there.

## Code review findings and improvements

| Finding | Evidence/status | Practical implication |
|---|---|---|
| Raw live frequency is presented more confidently than its checks justify | Confirmed from the Fret-test onFrame callback | Label it an estimate; display level/confidence and reject weak/noisy live readings |
| Microphone connection is not yet proven on the user's setup | No inspected real recording; permission/track checks are metadata | First improvement should be a dedicated input diagnostic with device/settings, waveform/level, mute response, and short record/playback |
| No dedicated hum filter or instrument separation | Confirmed in audio setup/detector | 50 Hz can be interference or a pitch-estimation error; determine from raw capture before choosing a filter |
| Firmware is pulse-commanded motion with monitoring, not continuous encoder position control | Confirmed in planner, pulse engine, and encFixTick guards | Raising a threshold permits more discrepancy; it does not repair lost motion |
| Slider and pick position lack independent feedback | Step counts and commanded PWM/estimated busy time | Clean press-encoder data alone does not prove slider placement or pick timing |
| Tempo ceiling uses model assumptions | Motion limits, margins, depths, servo estimate | It must be compared with loaded measurements, not treated as a measured motor maximum |
| Adaptive spacing can sound rhythmically wrong despite zero board lateness | Explicit planned interval extensions | Use strict rhythm or verify that no gaps are added when assessing faithful timing |
| Song onset matching is approximate and can associate noise | Energy detector plus run-fitted lag | Add inspectable audio/onset evidence and confidence; do not call match count proof of correct notes |
| Audio analysis runs on browser timers/main thread | setInterval and synchronous pitch work | Timing uncertainty and weak/decayed sound need measured diagnostics; no calibrated input latency claim |
| Large controller file and shared browser Runner increase reading difficulty | Many responsibilities share state; Calibrator/Monitor inherit test Runner | The index/flow maps help now; later separate generic command transport, audio capture, and analysis without rewriting behavior blindly |
| Firmware upload must use a known build/profile and preserve calibration layout | Existing default ESP32 profile and saved NVS | New CLI helper pins no full erase and validates cached binaries; a changed partition scheme still requires deliberate matching |

Strengths worth preserving: analysis is independent of expected pitch; microphone tests do not tune calibration; motion is timed independently of browser work; release/press are separate phases; saved values keep their storage format; Stop and fault events are explicit; preview is separate from Apply; and there are actual-controller and browser-flow regression tests.

The appropriate next work is input observability before altering pitch filters, followed by real recordings and encoder traces. The review does not diagnose the physical cause of the user's 50 Hz display or 57-degree stop. It identifies where to collect the evidence and which code makes each decision.

## Command-line build and upload

Arduino IDE 2 already delegates compilation and uploading to Arduino CLI ([official IDE repository](https://github.com/arduino/arduino-ide)). A terminal does not inherently provide a different faster compiler. The useful improvements are a stable build directory, incremental reuse, explicit parallel compilation, and uploading an existing binary without invoking compilation. Arduino CLI's upload command does not compile automatically ([upload reference](https://arduino.github.io/arduino-cli/1.4/commands/arduino-cli_upload/)); compile supports build paths and parallel jobs ([compile reference](https://arduino.github.io/arduino-cli/1.4/commands/arduino-cli_compile/)).

Installed toolchain inspected: Arduino CLI 1.4.1 shipped inside Arduino IDE; Arduino-ESP32 3.3.12. The helper is `C:\Users\nuamy\Desktop\self playing guitar 2\tools\guitar.ps1`. It defaults to Build, stores artifacts under the project's `work\cli-build`, and uses `esp32:esp32:esp32:EraseFlash=none`. That is the same ESP32 Dev Module/default-partition profile used for this project's verified builds, with full erase explicitly disabled. If a different partition scheme was used in a previous IDE upload, match that layout deliberately before flashing; disabling full erase alone is not a promise about an unrelated partition layout.

Open PowerShell and run:

```powershell
Set-Location -LiteralPath 'C:\Users\nuamy\Desktop\self playing guitar 2'
.\tools\guitar.ps1 Ports
.\tools\guitar.ps1 Build
```

After identifying the actual COM port and disconnecting the website's USB session/Serial Monitor:

```powershell
# Example port only: replace COM3 with the guitar's detected port.
.\tools\guitar.ps1 Upload -Port COM3

# Reuse an already verified build without compiling again:
.\tools\guitar.ps1 Upload -Port COM3 -SkipBuild
```

Upload automatically reuses a verified unchanged build; otherwise it builds incrementally first. SkipBuild forbids compilation and requires a verified existing build. Verification checks the firmware-source fingerprint, board profile, presence of the application image, and hashes of the compiled binaries. A stale SkipBuild request, invalid/missing port, or failed build blocks upload. It does not guess a COM port or automatically disconnect applications. Run Build explicitly after changing the installed toolchain or libraries. A serial-port scan did not detect a board during this review, so no physical upload was attempted. The artifact may be built and ready even without a board connected.

Jobs=0 lets CLI use available CPU cores; `-Jobs 4` limits compilation parallelism. UploadSpeed defaults to the board profile's 921600 and can be lowered, for example `-UploadSpeed 115200`, if the board/cable cannot reliably upload at the higher speed. This controls flashing speed, not motor speed or the page's 115200-baud control connection. The script can accept explicit Arduino CLI/data/sketchbook paths when installation locations differ.

For ordinary future work, use the command line as requested. A browser-only change still only requires refreshing the browser; it does not require rebuilding/flashing firmware. A firmware upload resets the board, so reconnect the page and establish the physical references before movement.

## Learning sequence and glossary

Suggested short lessons, each followed by the user's questions: (1) the two running programs; (2) follow one button through tx/serialTick/handle/onLine; (3) microphone capture and prove raw input; (4) live pitch versus final assessment; (5) read one song note and trace the state machine; (6) encoder measurement versus command and correction; (7) storage and calibration; (8) tests, edits, and command-line builds. Use this reference rather than re-reading the whole code for each lesson; revisit source only for exact syntax, changed files, or an unresolved claim.

| Term | Plain meaning |
|---|---|
| Function | A named group of instructions that can be called |
| Class/object | A definition for a component and one instance holding its state |
| Callback | A function supplied for another component to call later |
| State/state machine | What stage an operation is in, plus rules for its next stage |
| Queue | Waiting work in a defined order |
| Promise/await | A future result, and waiting for it without stopping all browser events |
| API | An interface provided by the browser or platform |
| Sample | One numerical sound measurement |
| Frame | Here, one analysed object made from a recent block of samples |
| Waveform | How the sound signal changes over time |
| Hz | Repetitions per second; a frequency, not a volume |
| RMS/dBFS | Signal-level calculations; dBFS is relative to digital full scale |
| Pitch estimate | A computed guess about the repeating sound's fundamental frequency |
| Confidence | The detector's periodicity score, not a calibrated correctness probability |
| Clipping | Signal reaching the digital limit and flattening/distorting |
| Onset | An estimated sound-start event |
| Latency | Delay between events, such as command, contact, and measured input |
| Model | A prediction from assumptions/settings rather than a direct measurement |
| Threshold | A decision boundary, such as permitted encoder discrepancy |
| Firmware/binary/upload | Board program, its compiled machine-code file, and writing that file to the board |
| Cache/incremental build | Reusing previously compiled work when inputs are unchanged |

## Validation note

- On December 2, 2026, the complete host verification passed: 24 actual-controller scenarios, 532,445 quintic samples, 1,308,382 cruise ticks, servo PWM tests, 156 synthetic pitch cases, browser command/startup flows, song-monitor cases, press-default cases, and the mock CLI wrapper checks. Mock upload messages refer only to the test double.
- Real command-line compilation in the production project passed with Arduino CLI 1.4.1 / Arduino-ESP32 3.3.12. Program size: 375,791 bytes; static RAM: 27,168 bytes. The first build in the new project build folder took 153.082 s; an unchanged repeat took 52.622 s. The installed SDK/global caches already existed, so the first number is not a completely cold machine/toolchain benchmark.
- The application binary was identical across those two builds: SHA-256 `4530296ED58847188BF48C00F7D0C866C45B5AF5A97E6434046472115A802B7C`. Firmware-source fingerprint: `4E61DBD23C423520CCE2F15F3053C99952E7DEA84DE36DD9CF90A8A8823AC825`.
- Those measurements compare cache states on the same CLI workflow, not CLI versus IDE. No real upload time was measured; CLI detected no connected board. No real microphone recording, guitar movement, calibration write, or firmware flash was performed during this review.
- `SOURCE_INDEX.md` / `SOURCE_REVIEW.json` identify the final reviewed source edition and line locations. The installed build manifest is under the production project's `work\cli-build\guitar-build.json`; it is not included as a portable prebuilt-firmware package.
