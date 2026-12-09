# Two String Studio — local prototype

Open **`index.html`** in Chrome or Edge. There is no install, build, server, account, or internet dependency. Keep the files together. Open **`microphone.html`** for the separate signal inspector; it starts off and requests capture only after **Enable microphone**.

This prototype has no hardware transport. It never opens a serial/MIDI port, sends a motor command, uploads firmware, or writes calibration. It is separate from the existing single-string controller.

## Try it

1. Play, pause, seek, and change quarter-note BPM. Written durations are outlined; colored fills show intended gates. String 1 is the E4 reference. B3 is the editable user-configured string 2 target; A3/G3/E3/D3/E4/custom entries are tuning scenarios.
2. Inspect the two fret rows, illustrative preparation windows, and score-decision table. Change tuning and try the competing-pitch / three-voice diagnostic scores. No score pitch is silently transposed, dropped, or octave-folded.
3. Compare strict score timing with explicit model-gap insertion. Both keep the written score as a reference. The original four-bar demonstration uses **48 quarter notes per minute**, with 60% gates, to make the example preparation easy to inspect. It is original test material, not a third-party arrangement.
4. Choose **Static overview** to hold notes and timelines fixed while the playhead moves. This is the default when the browser reports reduced-motion preference. Seek and the text table also work without playback.
5. Load `sample-score.json`, or export the current score to see the accepted schema. Local imports have a 5 MB limit and at most 2,000 notes. Unsupported versions, nonfinite values, unknown articulations, invalid durations and overlapping same-voice rests are rejected.

The score uses integer ticks (`ppq`), concert MIDI pitches, explicit onset/duration, gate ratio, pluck articulation, tempo beat units, and meter maps. An imported score must keep string 1 at E4; no transposition is applied. Calibration fields are deliberately not accepted as measured evidence.

## What the planner establishes

Pitch candidates are exactly `pitchMidi - openMidi` within frets 0–12. Each string can hold one target voice at a time; a two-note request can still fail if both pitches need the same sole string. More than two simultaneous required voices exceeds capacity. Other failures are labeled **no allocation found in the bounded search**, which does not prove global impossibility.

Allocation uses a **32-path beam search**, not a globally optimal solver. Its costs use an **illustrative** 647.7 mm scale, 300 mm/s slider limit, 2,000 mm/s² acceleration, 80 ms press/release, 50 ms settle, 40 ms pick lead, and 180 ms pick recovery. The controls can alter several assumptions. These are not measured settings, certified limits, or the production trajectory profile. Physical feasibility remains **unknown**, including when the illustrative plan fits.

The model retains carriage location through open notes, allows released travel during an open hold, and delays contact until that hold ends. Connected full-gate same-fret reattacks retain pressure. Detached notes reserve a gate-end release. Initial preparation may occur before time zero. Pick crossing, acoustic sustain, damping, real limits, mechanism coupling, gauge/tension compatibility, and encoder-to-carriage accuracy remain unvalidated. A release does not establish silence; slides/bends are not implemented.

## Signal and imported evidence

The microphone page shows real input device/settings, waveform, RMS/dBFS, peak, clipping and buffer reads. Overlapping analyzer windows are explicitly **not** counted as unique ADC samples. Capture state, silence, input energy, mute, failure and stale reads are separate. It has no speaker path, audio upload, saved recording, synthetic waveform, expected-pitch fallback or dyad-verification claim. Disable/cancel stops tracks and analysis; a late permission result is discarded and its tracks stopped. The actual microphone and audio quality on the user's setup have **not** been tested.

The simulator can read the existing **song-monitor report version 2** JSON. Board pluck-command times and estimated host acoustic-onset times appear in separate columns. Imported single-string evidence stays independent of the simulation; unknown clock alignment withholds acoustic delay/cross-score comparison. Even an imported board/host sync does not align that recording to this simulation. Raw report data remains in memory; it never executes or initiates capture.

## Verification

With Node 20+ installed, from this folder:

```powershell
node --test tests/*.test.cjs
```

The included 29 tests cover pitch assignment, competing strings, voice capacity, tempo, gates/rests, invalid imports, explicit model gaps, carriage state, connected reattacks, DOM transport/import rendering, real-sample data flow, silence, clipping, denial, cancellation and cleanup. Regression tests explicitly delay an old context close while a new capture starts; the old disable/failure cannot overwrite the new live state. The two independent versions of those adversarial tests in the adjacent review harness also pass (31 tests when run together).

Optional real-browser smoke test (a disposable profile and mocked capture APIs; **no real microphone**):

```powershell
$env:CHROME_PATH = 'C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe'
node tests/browser-smoke.cjs
```

The default executable is installed Chrome; `CHROME_PATH` can select Edge/another Chromium. The successful backend was **Microsoft Edge on Windows**. The script launches `--headless=new --disable-gpu --no-first-run --no-default-browser-check --disable-extensions --user-data-dir=<disposable test directory> --remote-debugging-port=0 about:blank`, then drives only that isolated target. Local debugging needs localhost access; the workspace sandbox denied it until the test was run with the permitted local-debugging override.

This smoke test passed and checked direct `file://` startup, transport/seek, tuning/conflicts, a 390-pixel layout, zero automatic device access, microphone-off and denied states, and no runtime exceptions. Screenshots are in `tests/screenshots/`. No user tabs/profile, real microphone, serial device, guitar, motor, or firmware was used.

## Files

- `index.html`, `styles.css`, `app.js`: score simulator and original canvas visuals.
- `score.js`: pure validation, pitch mapping, tempo conversion, assignment/planning and legacy report parser.
- `microphone.html`, `mic-page.js`, `microphone.js`: independent opt-in input inspector and cancellable capture lifecycle.
- `sample-score.json`: exportable original demonstration.
- `tests/`: Node/DOM/microphone checks and optional isolated browser smoke test.

Copy this entire folder to `next/two-string/prototype` when distributing it. The existing control website and firmware do not need any changes.
