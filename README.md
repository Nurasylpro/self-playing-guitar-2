# Self-playing guitar

A robot that plays a real guitar melody on two strings, B3 and E4, with 12 frets each. For every string, one stepper slides a finger along the neck, a second stepper presses it down through a Bowden cable, and a servo moves the pick. Encoders check that each stepper really moved.

- Video, Jingle Bells: https://youtu.be/BX5LUuEWzBA
- Video, the first prototype: https://youtu.be/ysvA7sxk5Fc

**The current version is in [self playing guitar 2 strings](<self playing guitar 2 strings/README.md>)**: firmware, control page, wiring and upload steps.

| Folder | What it is |
|---|---|
| `self playing guitar 2 strings` | Current two-string version |
| `arduino-libraries` | The modified FastAccelStepper library the firmware needs (MIT license) |
| `firmware`, `web`, `docs`, `tests`, `tools` | Earlier one-string version |
| `next` | Experiments between the two versions |

The rest of this page describes the earlier one-string version.

## One-string version

The full software walkthrough is [SOFTWARE_REFERENCE.md](<docs/SOFTWARE_REFERENCE.md>), with a [source/function index](<docs/SOURCE_INDEX.md>) and file hashes in [SOURCE_REVIEW.json](<docs/SOURCE_REVIEW.json>). It covers what each component does, microphone limitations, actual versus estimated values, encoder stops, tests, and the learning sequence. Review edition: December 2, 2026.

Command-line workflow: use [tools/guitar.ps1](<tools/guitar.ps1>) with `Ports`, `Build`, or `Upload -Port COM3` (replace the example port with the detected guitar port). Upload reuses verified unchanged firmware, otherwise builds first. `-SkipBuild` refuses a stale build instead of compiling. It explicitly disables full-flash erase. Disconnect the website USB connection and Serial Monitor before a real upload; see the reference for the board-profile and caching details.

The firmware entry sketch is `firmware/guitar_robot/guitar_robot.ino`; keep all its neighboring files present. The preferred build/upload workflow is now the command-line helper above. It uses the **ESP32 Dev Module** profile and Arduino-ESP32 **3.3.12**, with built-in Preferences, Wire, timer, and PWM APIs; no stepper library or open Arduino IDE window is required.

Open `web/guitar_control.html` in Chrome or Edge and use **Connect USB** at 115200 baud. The existing page, navigation, jog controls, saved fret positions, manual press-depth workflow, servo calibration, and all 15 songs are retained. Close any serial monitor before connecting. No board was flashed or erased during development.

**Save current as press** on **Press (rope)** captures the completed press at **fret 1** as the reference (`pressDeg`) and also saves that depth for fret 1. **Press per fret** has an always-visible save button: at fret 1 it saves the reference; at other frets it saves an individual correction. Home, neutral, and idle movement are required. Saving is blocked during microphone tests, playback, and another calibration save. Refresh the page with Ctrl+F5; this feature uses existing firmware commands and requires no additional firmware upload. Keep all four website files together, including `press_defaults.js`.

## Photo-based press defaults: calculate, review, apply

On **Press per fret**, calibrate fret 1 with **Go and press**, the card's Wind/Unwind adjustments, and Pluck. Use **Save current as default (fret 1)**. These adjustments change the additional press depth; the separate Press page's tension Wind/Unwind controls continue to adjust neutral tension.

Open **Calculate defaults from fret 1**. The first estimate uses your approximate 35.7 mm fret-1 measurement and the photo's 28.8 mm at fret 12: a 6.9 mm total reduction. Enter a different estimated fret-12 target if needed. The photo measurements for frets 6–12 (32.7, 31.8, 30.8, 29.7, 29.8, 27.8, 28.8 mm) appear beside the estimates for comparison. A smooth decreasing line is a starting approximation; a photograph does not establish the mechanism's exact geometry or force law.

The rule is linear in **fret number**:

`ropeMm(fret) = firstMm + (lastMm - firstMm) * (fret - 1) / 11`

For first=35 mm and last=28 mm this is 0.63636 mm less per fret: fret 1=35, fret 6≈31.82, fret 12=28. Conversion uses the current configured spool diameter: `degrees = ropeMm * 360 / (pi * spoolMm)`, rounded to the firmware's 0.1-degree storage precision. These are additional depths beyond neutral; existing carriage-dependent rope following is already separate and is not added twice.

1. **Calculate defaults** produces a preview with existing depths, proposed depths, rope lengths, and earlier photo data. It does not write guitar settings or move motors. A saved fret-1 depth matching the reference and valid positions for all twelve frets are required.
2. **Apply to all 12 frets** explicitly replaces the twelve stored press depths. Each write waits for its acknowledgement; a final FRETS readback checks the saved values. Applied depths are ordinary `fdepth` values used by manual press, songs, and the microphone fret test, including after a power cycle. No movement, homing, fret-position write, or automatic tuning is performed.
3. **Use default** beside one row writes only that row's current calculated estimate. It now copies the estimated value into that fret's saved depth rather than clearing it to the uniform firmware fallback. Test the result with Go and press. Manual Save at other frets keeps individual corrections until another Apply replaces them.
4. **Download calibration data** exports the preview, previous depths, confirmed/unconfirmed saves, current saved measurements, and relevant settings. This is useful for comparing later runs and refining the model. Reports and calculations stay local.

Rechecking and saving fret 1 updates the reference; the browser retains the last chosen total reduction when possible. Calculate again and inspect the new preview before Apply. An edited endpoint or changed settings/fret data invalidates the prior preview. Profile preference storage is local to this browser; confirmed fret depths are stored on the ESP32. Failed writes, disconnection, restart, Stop, or timeout halt the batch. Earlier confirmed writes remain saved; an unacknowledged in-flight write is reported as unconfirmed. Reload before continuing. A batch is not an atomic transaction.

## Musical timing, variable spacing, and smooth movement

Upload this firmware once (ESP32 Dev Module, flash erasure disabled), then Ctrl+F5 the existing control page. Older firmware is blocked from the new Play controls so a refreshed page does not silently keep using the old player. Existing saved fret positions, press depths, servo endpoints, geometry, and base speed/acceleration settings are preserved.

On **Song**, select a melody, enter the target BPM, choose spacing, and press **Check timing plan**. **Play** works without a microphone. **Play & listen** adds local microphone timing collection. A displayed 6.9 or 10 BPM from the previous planner was a whole-song timing-model result, not a measured maximum motor speed.

- **Adaptive spacing** (default): keep the requested BPM as the base for written note values. Extend only intervals that need additional preparation time. The plan reports the number of added gaps, their total time, and the planned duration from first pluck to score end. This changes the original rhythm; a 120 BPM base with gaps is not uninterrupted 120 BPM playback.
- **Strict rhythm**: preserve the original spacing proportions and reduce BPM in advance if any transition cannot fit. This is the mode for keeping the score's rhythm. The ceiling remains a model of the current settings and saved positions, not a measured hardware limit.

Both modes budget release, carriage travel with rope following, press, settle, servo swing, and an audible hold interval. They anchor the entire performance schedule to the first prepared note and accumulate fractional milliseconds, avoiding rounding drift on short notes. A missed deadline over 25 ms stops playback; no unplanned catch-up or overlapping press stroke is used. Note order and original beat values, including Happy Birthday's short pickups, are retained.

The default **Smooth cruise** profile uses jerk-limited acceleration ramps, a cruise phase when distance permits, and a smooth stop. Velocity and acceleration start and finish at zero. Both axes share the same progress; there is no floating-point calculation in the pulse ISR. Ramps default to 80 ms and are adjustable from 20 to 250 ms under **Smoothness and note hold**. Larger ramp times lower jerk. The previous quintic profile remains available. Song motion uses the same configured velocity, acceleration, and 8000-pulse/s caps in both profiles.

The default `songSpeedPct=200` targets twice the saved slide/press speed and four times their saved acceleration, bounded by the settings' absolute maxima and pulse cap. It does not verify those speeds under load. Manual calibration and homing keep their existing quintic profile and limits. In one simulated 237.8-degree press stroke, smooth cruise took 457 ms instead of 619 ms, about 26% less time at the same limits. This is a model comparison, not a physical speed measurement. The preparation budget retains 15% margin plus 25 ms overhead.

### Note values and hold

At a quarter-note tempo, one beat is `60000 / BPM` milliseconds. In `songs.h`, `beats=1` is a quarter note, `.5` an eighth, `.25` a sixteenth, `1.5` a dotted quarter, and `2` a half note. At 120 BPM these take 500, 250, 125, 750, and 1000 ms respectively. Tempo, rhythmic spacing, and articulation are distinct controls; see the [Open University's introduction to tempo and articulation](https://www.open.edu/openlearn/history-the-arts/music/an-introduction-music-theory/content-section-2.4/?printable=1).

**Fretted-note hold target** defaults to 100%, keeping repeated fretted notes connected. A smaller percentage requests earlier release; detached repeats require release and re-press preparation. Holds shorten when an upcoming move needs time. The `songHoldMs=120` audible-hold floor also shortens for short written notes, while always allowing the estimated MG996R swing to finish. The board reports the actual planned hold target for each note. It waits to apply the next press until near its deadline rather than pressing unnecessarily early during a gap.

Each note also supports optional metadata, preserving existing two-field entries:

```cpp
// {fret, written beats, hold fraction (0 = page setting), extra spacing in beats}
{7, .5f, .85f, .25f}
```

At 120 BPM this requests an eighth note, starts release after a 212.5 ms hold target, and adds 125 ms of written spacing. Motion preparation may require more time. The existing songs retain their original notes and beats; their hold defaults come from the page. Releasing a fret can leave the open string ringing, so these controls cannot guarantee a silent rest without a verified damping mechanism. Open notes decay naturally.

Movement order is explicit: **release → confirm released shaft position → slide with rope following → press at the saved depth → settle → pluck**. A separate press stroke is never added during carriage travel. Slide and spool still move together to maintain the rope. After an open-string pluck finishes, the lifted carriage can pre-position for the next fretted note while open notes ring. Connected repeated fretted notes stay pressed. These optimizations use the same path/trim planner and speed limits as actual execution.

A large press stroke can still exceed a short Happy Birthday interval at 120 BPM with the current settings. Adaptive mode reports a planned local gap; strict mode lowers the whole-song tempo. Neither option establishes that this guitar can play the unaltered score at 120 BPM. Keep your working depths and use the real timing report to assess verified motor limits and mechanics.

UART transmission has a 4096-byte output buffer so state/telemetry replies do not normally block the main beat scheduler while the hardware timer continues generating coordinated steps. USB command flooding is still not an appropriate load for rhythmic playback.

### Encoder alerts

The ESP32 checks commanded-minus-measured press-shaft angle after each 4 ms encoder update. **10°, 20°, and 30° are warning bands**, separate from the moving stop limit. They use hysteresis and never change saved depths. A return below 8° emits an explicit recovery event, so the log can distinguish a transient warning from a lasting error.

Under **Song → Encoder tolerance during songs**, `encMoveDeg` defaults to **60°** (editable 20–90) and `encMoveMs` to **100 ms** (editable 20–500). While song stepper motion is active or queued, an error must continuously exceed the moving limit for that duration to stop playback. A moving error of **90° or more for 20 ms** triggers an emergency stop. Outside song motion, the existing general 30°/20 ms stop remains. The simulated recoverable 57.1° moving-error case previously stopped after about 20 ms; it now completes when the error returns near zero before the move finishes. This proves the software distinction, not the physical cause of the user's screenshot.

Completed-position checks remain strict: a released position with 10° or more error blocks travel, and a pressed position with 20° or more error blocks plucking. A stationary song error over 20° for 20 ms also stops playback. A persistent 57° error is therefore not accepted as a correct completed press/release. Loss of encoder communication/reference during a song stops it as well. Set both moving fields to 20 to select legacy moving sensitivity.

There is **no automatic shaft correction during a song**. After a position fault, motion is stopped and neutral/encoder references are invalidated; playback does not automatically resume or wind to compensate. Inspect the finger/rope and re-establish neutral with the finger up. Ordinary small return-to-neutral errors between 0.5° and 10° may be corrected while released and idle, in up to three attempts. A new moving threshold cannot repair lost steps, a slipping rope/spool, or an invalid encoder reference.

The fault event records commanded angle, measured angle, error, moving/stationary state, phase, note, time, and active threshold before the references are invalidated. The page shows the recorded stop error rather than presenting an old warning as a live measurement. Timing JSON retains the fault snapshot and recovery events, and peak summaries include warning/fault events even when playback stopped before the next note or browser poll. Both timing and calibration exports now include motor speed/acceleration and song-profile settings. Upload the updated ESP32 sketch once with flash erasure disabled and refresh the page; this change requires firmware, unlike the preceding website-only press-default feature.

### Choosing BPM and movement speed

BPM sets the music clock: `60000 / BPM` milliseconds per beat. At 120 BPM a one-beat note has 500 ms before the next note, a half-beat note 250 ms, and a quarter-beat pickup 125 ms. The mechanism must complete the needed hold/release/travel/press/settle and servo swing inside that interval. For example, a transition requiring 800 ms permits at most 75 BPM if it has one beat, but only 18.75 BPM if the score gives it a quarter beat. That bottleneck is a property of the transition and settings, not a universal motor BPM limit.

Use **Check timing plan** for the selected song's modeled strict ceiling. Strict rhythm preserves the written proportions; adaptive spacing extends intervals and changes the performed rhythm. The UI accepts 10–600 requested BPM, but that range is not a hardware capability claim. Higher configured velocity can shorten cruise; short moves may be dominated by acceleration, ramps, settling, or the servo. The 2× movement option also targets 4× base acceleration, within absolute/pulse limits, so a larger multiplier can worsen tracking when load/torque is the constraint.

For a repeatability baseline, retain the calibrated depths, use 1× movement and 80 ms ramps, and collect Play & listen data. Increase one setting at a time, checking sound, physical carriage placement, settled encoder error, and board timing before increasing BPM. Real loaded maximum tempo and whether the screenshot's 57.1° recovers remain unmeasured; the supplied press-calibration JSON alone contains no encoder trace.

### Play and collect microphone timing

On **Song → Microphone timing data**, choose the input and use **Enable microphone** to verify that the live meter reacts. **Play & listen** requests access if needed, synchronizes browser/board clocks with five round trips, captures a short background sample, then starts playback. Keep the tab visible. Permission errors, silent input, missing samples, and a disconnected microphone are displayed; absent sound onsets are not assigned invented timings.

The table and downloads separate:

- **Board late ms:** actual firmware pluck-command time minus the planned deadline, measured on one clock. Adaptive gaps are part of that schedule, not board lateness.
- **Ready margin ms:** how early note preparation finished before its pluck deadline.
- **Planned gap after ms:** extra interval beyond the score's spacing after this note. A note with a planned gap reads **ON PLAN · ADDED GAP** when board and sound estimates otherwise pass.
- **Hold target ms:** the planned time from pluck command until release begins, subject to servo completion. This is not a measured acoustic sustain duration.
- **Sound delay ms:** estimated microphone onset minus the pluck command, including servo travel and microphone/browser input latency.
- **Sound variation ms:** acoustic delay relative to that run's median, useful for locating changes that sound unusually late.
- **Encoder peak:** the maximum sampled shaft error since the previous note, plus phase and warning events in JSON.

The collector samples short audio-energy windows about every 20 ms, stores onset candidates and pitch/level summaries locally, and aligns the sound sequence to commands with a common estimated input/servo lag. It handles sound arriving after the next fast-note command and uses each onset at most once, in order. Browser input latency is not calibrated: acoustic timings are estimates, not proof of millisecond physical lateness. Noise, servo clicks, clipping, overlapping notes, or a weak signal can make association ambiguous. See the [AnalyserNode sample API](https://developer.mozilla.org/en-US/docs/Web/API/AnalyserNode/getFloatTimeDomainData); [AudioContext timestamps](https://developer.mozilla.org/en-US/docs/Web/API/AudioContext/getOutputTimestamp) concern output timing and are not used as an input-latency measurement. The board's own lateness and phase timing remain useful when the microphone yields no clear onset.

**Timing CSV** contains per-note results; **All timing data** (format version 2) includes actual settings and saved fret coordinates/depths used for the run, phases, warnings, board/host synchronization uncertainty, input levels, and onset candidates. Audio recordings are not uploaded or saved. Memory limits are 50,000 summary frames and 10,000 onset/encoder entries each; truncation is flagged in JSON. The listener only sends read-only queries, PLAY, and STOP. It does not tune or change calibration values.

Regression evidence: a former player was reproducibly off by up to **6548 ms** between beats with a 237.8-degree stroke and representative long travel. The previous strict-only planner reduced Happy Birthday requested at 120 BPM to 6.9 BPM in that fixture. The updated adaptive player kept a 120 BPM base, planned 18 local extensions, played all 25 notes, and stayed within **1 ms** of its planned intervals. Strict rhythm improved to a modeled 8.7 BPM with the new profile and stayed within **2 ms** of intervals. These fixture numbers are not measurements of this guitar. The tests also check that the press stroke is stationary, release waits for the servo, and detached same-fret notes release and re-press without altering saved values.

## Microphone fret sound test

The **Fret sound test** page now follows **Start → one fret → result → Continue**. It uses the already-saved positions and depths. Upload the updated ESP32 sketch once for the MG996R full-speed pluck command, with flash erasure disabled. Then refresh the control page (Ctrl+F5). Keep `web/fret_test.js` beside `web/guitar_control.html`.

1. Connect USB, finish Home and Set Neutral, and switch all three motors on. Wait until motion stops.
2. Open **Fret sound test** and press **Start**. Allow microphone access if requested. Input selection and microphone controls are under **Microphone and test options**. Browsers require permission and a secure context, which includes a local file or localhost. See the [getUserMedia documentation](https://developer.mozilla.org/en-US/docs/Web/API/MediaDevices/getUserMedia).
3. The open string is fixed to **E4 = 329.6275569 Hz** at A4 = 440 Hz. For fret `n`, the expected pitch is `329.6275569 × 2^(n/12)`: fret 1 is F4 at 349.2282314 Hz and fret 12 is E5 at 659.2551138 Hz. The 647.7 mm scale gives theoretical nut-to-fret distance `647.7 × (1 − 2^(-n/12))`; fret 12 is 323.85 mm from the nut. Length alone does not determine open-string pitch. The saved carriage coordinates are used as calibrated; theoretical distances do not overwrite them. The pitch relation follows [equal temperament](https://websites.umich.edu/~mejn/tsom/chapters/chapter2.pdf).
4. The system starts directly at fret 1: lift, move to its saved position, apply its saved depth, settle, strum at the MG996R's maximum-speed command, listen, then release. The large result shows expected Hz, heard Hz, signed difference in Hz and cents, and pass/sharp/flat/unclear status. A missing depth uses the existing default; all twelve carriage positions must be saved before starting.
5. Read the result, then press **Continue** for the next fret. There is no automatic advance, timeout to the next fret, or extra open-string measurement. Continue is disabled during movement/listening and cannot skip a fret when double-clicked. After fret 12 the test finishes. Stop also works while reviewing a result. Keep the tab visible during a run.
6. Download CSV for the summary or JSON for the summary plus timestamped encoder diagnostics. **Encoder diagnostics** holds the sampled peak shaft error during pressing and the median held error. Test options, encoder details, and history remain available while the main controls stay Start/Continue/Stop. The default pitch tolerance is 20 cents; 100 cents is one semitone.

The microphone estimates pitch from time-domain samples using the browser's [AnalyserNode API](https://developer.mozilla.org/en-US/docs/Web/API/AnalyserNode/getFloatTimeDomainData). Estimation is independent of the expected note so real pitch and octave errors are not hidden. Strong harmonics, noise, unstable/quiet notes, and clipping can prevent a reliable result. A pitch pass checks pitch and stability; it is not a buzz-quality assessment. Microphone processing stays in the browser; audio is not uploaded or stored in reports. Switch the microphone off with its button when finished.

Encoder error means commanded minus measured **shaft angle**. Resistance can change that difference, but it need not produce a large difference while the motor is holding position. Encoder lag is not a string-contact or force measurement and cannot establish correct sound. The warning level only labels observed differences; it never changes a saved depth or motor target. Browser polling is approximately every 80 ms, so short transient peaks can be missed. The current firmware's ordinary released-position correction remains in effect while the string is up. Missing encoder references are marked unavailable instead of reported as zero error.

The test sends only PING/CFG/FRETS/STATE, FRET, PRESS/PRESSTO, PLUCK FAST, and STOP. It sends no calibration-save, neutral-capture, probing, or tuning commands. Other manual moves/saves are blocked while it runs, including during the review pause; Stop and motor-off commands remain available. A USB loss, board restart, failed command, unexpected position/reference, microphone failure, motion/reply timeout, or backgrounded page cancels the run. The review pause waits indefinitely for Continue. Saved values are unchanged. The test has not yet been run against the user's physical guitar or microphone.

## MG996R maximum-speed plucking

Plucks now send the saved servo endpoint immediately instead of ramping its target in software. The MG996R's internal position controller determines physical speed and acceleration. There is no separate acceleration register in this PWM interface. The pulse frequency, saved endpoints, configured angle range, wiring, and supply configuration are retained.

The manufacturer specifies 0.19 s per 60° at 4.8 V and 0.15 s per 60° at 6 V. Movement scheduling uses the slower rated value plus a 40 ms PWM margin; that is an estimated busy time, not an output-speed limit or a measured shaft position. Actual motion still depends on load and supply. See [TowerPro MG996R specifications](https://towerpro.com.tw/product/mg996r/).

The new `pickFast` setting defaults to 1 for normal plucks and songs. Setting it to 0 restores the existing software glide using the unchanged saved `pickSpeed`. `PLUCK FAST` explicitly uses the maximum-speed command, including for the guided test. Manual servo jogging keeps its controlled glide. Existing setting and calibration values are not reset.

During an active direct servo swing, Stop removes its PWM and reports the servo off, since there is no external pick-angle feedback from which to command a known intermediate stop position. Re-enable **Servo on** or **All motors on** before another pluck. Physical stopping and loaded servo timing still need a hardware test.

## Hardware reference and discrepancies

The matching source was the neighboring original project's `firmware/guitar_robot` together with `web/guitar_control.html`. Its command/reply formats agree, and its motor wiring and directions agree with `firmware/slide_rope_test`. Older AccelStepper sketches use a retired pick stepper, different default pulley/spool sizes, and older press-direction conventions. The older hardware notes describe several stages of the project, including UART that was removed on December 1, 2026. This rebuild follows the current working standalone configuration:

| Connection | GPIO / behavior |
|---|---|
| Slide STEP / DIR / enable | 32 / 33 / 14; LOW enable; HIGH toward home with `slideRev=0` |
| Press STEP / DIR / enable | 18 / 19 / 23; LOW enable; HIGH winds with legacy-compatible `pressRev=1` |
| Pick servo | 26; MG996R, default full range 180 degrees |
| Home switch | 13 to GND, active LOW, internal pull-up |
| Press AS5600 | SDA 21, SCL 22; address 0x36, angle registers 0x0C/0x0D |
| Driver mode | TMC2209 standalone STEP/DIR, no UART writes |
| Default pulse scale | 1600 pulses/revolution on each axis, MS1 and MS2 to GND |
| Default slide / spool geometry | 80 mm per slide turn / 17 mm spool diameter, as in the current working sketches |

Valid saved settings take precedence over defaults. Check the actual pulley and diameter at the middle of the rope before changing geometry. Changes to direction, pulse scale, or geometry invalidate the relevant position references; Home and/or Set Neutral again.

The current source and website had no Touch implementation. The original glossary and older `encoder_test` define Touch as resting lightly on the string without fretting, stored as `guitar/touchDeg`, selected with `PRESS 2`, and captured with `CAP touchDeg`. Those manual controls are restored on the Press page. All carriage moves lift completely before traveling, including playback transitions. Touch is an explicit manual position, never inferred from encoder lag.

For motor noise, check the existing drivers' StealthChop/SPREAD hardware selection, microstep straps, Vref, and current/thermal settings against the actual board documentation. Firmware leaves their standalone mode intact. It cannot set UART-only hold-current or chopper registers through STEP/DIR. Smooth profiles cannot compensate for a slipping spool, changing rope layers, mechanical resonance, or inadequate holding torque.

## Motion and manual calibration

A 50-microsecond hardware-timer callback generates both axes' pulses independently of USB and I2C work in the main loop. The callback uses integer progress for the selected song profile or the existing manual/homing quintic. Both axes share progress, with zero endpoint velocity and acceleration. Duration accounts for **the entire commanded press-shaft rotation**, including rope payout, and each axis's configured speed, acceleration, and pulse-rate limit. Long-follow moves may therefore travel more slowly than `slideSpeed` when `pressSpeed` is the limiting axis. Missing timer callbacks lengthen motion rather than generating a burst of catch-up pulses.

Press/release and standalone Wind/Unwind use the same press speed and acceleration settings. Rope conversion uses `spoolMm`. The coordinate rule is:

`spool position = -slide mm × 360/(pi × spool diameter) × follow % + calibrated rope trim + additional press depth`

Legacy rope trims are interpolated between their saved carriage positions. Moves split at trim knots so the trim curve and both axes remain synchronized. The additional press stroke is separate from that baseline. No saved depth changes merely because the carriage moves.

1. Before the first Home after power-on, make sure the finger is physically up. The firmware has no trustworthy absolute press reference yet. Home finds the switch, debounces it, leaves it, and backs off by `homeBackoffMm` (default 3 mm) to establish zero. Missing/stuck switches have bounded travel. With valid references, a repeated Home lifts, follows the rope back, and retains neutral.
2. Wind/Unwind until the rope is just taut with the finger up, then Set Neutral. Its existing short encoder-direction test is asynchronous; Stop cancels it. Global Wind/Unwind adjusts the tension reference without changing the saved press stroke. This matches the current page's behavior.
3. Save carriage positions on the Slide page. On Press per fret, select a fret and choose Go and press. The finger lifts, travels, and applies that fret's saved depth, or the default `pressDeg`.
4. After the move finishes, use the card's Wind/Unwind adjustments and Pluck to listen. Those adjustments issue `PRESSTO` relative to the existing neutral, so they alter the additional press depth. Save records the **reported completed depth**, then Next fret continues. The page waits for motion before allowing Save and displays success only after the firmware acknowledges it.
5. Set the two servo positions on Pick. Song playback keeps the original songs, note order, alternating plucks, beat values, and per-fret depths. Choose connected or detached holds under Song. Open notes release the string and allow lifted carriage lookahead. The spacing planner reports gaps or a strict tempo reduction in advance; an unexpected deadline miss stops playback.

Stop cancels movement, queues, homing, neutral calibration, servo swing, and playback. It leaves the last counted step position and performs no subsequent automatic correction until another normal operation arms correction. Interrupted homing or neutral calibration requires establishing the reference again. USB Disconnect sends Stop before closing the port; physical unplug detection is not a firmware watchdog.

The encoder display includes commanded and measured shaft angle and their difference. Small return-to-neutral errors may be corrected while released and idle, with bounded attempts. Large errors or communication loss disable correction and request inspection/Set Neutral. The encoder is a shaft-position diagnostic: it cannot detect string contact or a spool slipping independently of the shaft. It never writes fret depth, rope trim, or tuning values.

## Storage compatibility

The ESP32's saved data lives on the board, not in either project directory. This implementation keeps:

| Namespace | Contents / handling |
|---|---|
| `guitar` | Existing float setting keys, including geometry, speeds, directions, Touch, and servo positions. Unrelated older keys remain untouched. `pressRev=1` retains its older HIGH-winds meaning. New `pickFast` defaults to 1 without overwriting `pickSpeed` or saved endpoints. |
| `fretmm` | Fret numbers 1–12 to float millimeters, used as the authoritative modern table. Cleared entries are saved NaN tombstones. |
| `frets` | Older signed step positions. Only when no modern entries exist, convert using the saved `slidePPR/mmPerRev`; leave the old namespace intact. The unset sentinel is excluded. |
| `fdepth` | Per-fret float press depths in degrees; absent/cleared entries use `pressDeg`. |
| `trim` | Older per-fret float rope-follow corrections in degrees, loaded without being overwritten. |
| Other namespaces | Kept untouched, including old encoder/probe data; no automatic probing is run. |

Invalid stored numbers are retained in flash and excluded from runtime use, with warnings for invalid settings. Neutral and encoder unwrapping are established per session as in the current source. The firmware has no factory-reset, auto-tune, microphone, pitch-measurement, or automatic depth-calibration command. Microphone comparison is the read-only website test described above.

## Command compatibility

Existing `STATE`, `CFG`, `FRETS`, `SONGS`, `SET`, `EN`, `ENALL`, `HOME`, `FARLIMIT`, `WIND`, `NEUTRAL`, `GOTO`, `JOG`, `FRET`, `SAVEFRET`, `SETFRETMM`, `PRESS`, `PRESSTO`, `FPRESS`, `PICKPOS`, `PLUCK`, `PLAY`, `STOP`, and `PING` are supported. `TOUCH` aliases `PRESS 2`; `CAP touchDeg`/`CAP pressDeg` manually capture the current additional depth. `FRET 0` releases without moving the carriage.

`PLUCK FAST` sends an immediate saved endpoint. The guided page checks the `pickFast` CFG entry before movement and asks for a firmware update if this capability is absent.

Reply prefixes remain `READY`, `OK`, `ERR`, `S`, `C`/`CEND`, `F`/`FEND`, `G`/`GEND`, `N`, and `FIX`. STATE adds `encValid`, `cmdDeg`, and `measuredDeg`. FRETS appends optional rope trim as a fourth field. Malformed/nonfinite arguments, queue overflow, out-of-travel moves, and saving calibration during motion are rejected explicitly.

The Press per fret card uses the compatible extension `FRET n depthDeg` to queue lift, travel, and press as one transaction. Plain `FRET n` keeps its existing released movement. If a combined request is invalid or the queue is full, none of its moves are added; a failed carriage move cannot leave a separate press command acting at the previous fret.

## Verification

Run `tests/verify.ps1` with g++, Node.js, and an installed Arduino ESP32 platform. Use `-Cxx 'C:\msys64\ucrt64\bin\g++.exe'` if g++ is not on PATH; use `-ArduinoCli <path>` for another Arduino installation. `-SkipEsp32` runs host checks only. All test build files go into `work/verification`. The script only compiles and simulates; it never uploads.

Verified on December 1, 2026:

- ESP32 Dev Module compilation using Arduino CLI 1.4.1 and Arduino-ESP32 3.3.12.
- 24 scenarios executing the actual C++ controller and pulse ISR with simulated GPIO, endstop, encoder, USB input, time, and Preferences storage. These include storage migration, motion and Stop, encoder faults, all-song playback, strict/adaptive rhythm, optional note metadata, detached repeats, and fractional-beat scheduling.
- More than 532,000 sampled fixed-point motion-profile checks, including extreme pulse scales, signed endpoints, and press-limited duration.
- Actual website JavaScript command/reply handling using firmware-generated replies, completed-depth saving, adjustment gating, Stop, Touch, Wind/Unwind, and existing button command wiring. This uses a small DOM test double, not a real browser or USB device.
- Press-default checks: 35-to-28 mm endpoints and intermediate interpolation, spool conversion and rounding, reference capture, nonwriting calculation, confirmed bulk and single-fret Apply, final readback, stale/missing input rejection, manual-control locking, partial save errors, and disconnection. The complete page test exercises the new module through the real page serial handler and checks that automatic refreshes do not interrupt the batch.
- Existing song note order and beat values are unchanged. The Note structure adds optional hold and gap fields.
- Microphone test: 156 synthetic guitar-like tones across 44.1/48/96 kHz sample rates and 13 frets on four open-string pitches; strong second/third harmonics and added noise. Checked silence, random noise, sharp/flat/octave results, unstable pitch, clipping, insufficient signal, and insufficient samples.
- Simulated microphone/serial runs: all 12 frets plus open reference, one-fret/manual-reference mode, saved depths unchanged, encoder differences reported independently of pitch, encoder unavailable, Stop during pressing/listening, missing reference, invalid travel, rejected commands, board restart, USB loss, reply timeout/stalled writer, and microphone permission/cleanup races.
- Guided E4 tests: fixed frequencies and scale length, first measurement at fret 1, all 12 results in order, indefinite Continue pauses, no automatic advance, double-click protection, release between results, Stop while paused, missing positions, and firmware capability checks. Complete DOM initialization tests cover the result card, signed Hz/cents, history, encoder details, and Continue button.
- MG996R PWM tests: immediate endpoint write without waiting for a ramp/update, estimated busy interval, removal of PWM on Stop during a direct swing, existing glide mode, persistent mode setting, timer rollover, and explicit FAST command validation.
- Smooth-cruise tests sample fixed-point synchronized progress and check phase continuity, zero endpoint velocity/acceleration, velocity and acceleration ceilings, pulse limits, and ramps of 20, 80, and 250 ms.
- Rhythm and microphone regressions cover realistic large strokes, Happy Birthday at requested 120 BPM in both modes, phase-order/pick-completion checks, speed scaling, nonmoving PLAN queries, missed-deadline stop, 10/20/30-degree alerts, all 15 songs, onset matching with latency longer than note spacing, board/acoustic timing separation, clock rollover, and listener failures.
- Moving encoder checks: a recoverable 57.1°/40 ms lag completes; 70° beyond 100 ms stops; persistent 57.1° stops after movement; 95° stops via the 90° emergency rule; legacy 20°/20 ms sensitivity remains selectable; after-fault motion and automatic correction stay disabled. Fault snapshots, recovery events, and threshold validation are checked.

Protocol additions: `PLAN n [bpm]` emits `R song|requested|baseOrEffective|strictLimit|limitingNote|needMs|speedPct|holdMs|AorS|gapCount|addedMs|durationMs|rampMs|profile`. `N` keeps its first six fields and appends `performedIntervalMs|scoreIntervalMs|holdTargetMs`. `SYNC` emits `K boardMilliseconds`. `T note|phase|clock|deadline`, `E band|error|phase|note|clock` (band 0 = recovery), `DFAULT note|phase|clock|reason`, and `DONE` supply diagnostics. `DFENC error|commanded|measured|moving|phase|note|clock|limit|durationMs` records a position fault before stopping. STATE reports `rhythm=2`, `encGuard=2`, moving-error settings/state, and `faultEncValid`, `faultEncErr`, `faultEncCmd`, `faultEncMeasured`, along with the existing timing/profile fields. New saved protection keys are `encMoveDeg` and `encMoveMs`; existing calibration keys/formats remain. Keep all four website files together.

Physical tests still required: actual Home direction and backoff, far-limit clearance, finger lift and rope tension throughout travel, encoder direction/magnet/shaft agreement, Wind/Unwind length, saved depths at every fret, pluck positions, loaded motor speed/noise/temperature, Stop under load, songs at the intended tempo, and a power-cycle check of real NVS retention. Simulations do not establish mechanical correctness or sound quality. No real USB session, upload, NVS erase, or hardware motion was performed.

## Standalone motor speed tests

For command-line upload and interactive slider / unloaded press tests, see [the motor test guide](docs/MOTOR_SPEED_TEST.md). Run `tools/motor-test.ps1`; this is separate diagnostic firmware and does not modify saved calibration or automatically apply measured limits. Direction settings are editable without reflashing. Restore normal firmware with `tools/guitar.ps1 Upload -Port COMn` after testing.

The current FastAccelStepper main-motion repair and 70% settings are described in [MOTION_REPAIR.md](docs/MOTION_REPAIR.md). Refresh the control page and use Settings -> Apply 70% movement settings once after uploading; stored board settings survive firmware updates.

Matched speed/acceleration limits now enforce the configured press-shaft limits during rope following. See [MATCHED_MOTION.md](docs/MATCHED_MOTION.md). The control page displays compatible travel limits and requires matched-motion firmware before applying the profile.

## Current website movement tests

Use the new Movement tests page for coupled slider/spool travel and loaded tapping at frets 1, 5 and 12. Limits are temporary until both tests pass and you select Apply passed limits to songs. There is no automatic 70% reduction; songs use 100% of the chosen applied limits. See [WEBSITE_MOTION_TESTS.md](docs/WEBSITE_MOTION_TESTS.md). Earlier instructions about the 70% settings button are historical.
