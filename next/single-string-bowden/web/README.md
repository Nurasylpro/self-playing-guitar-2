# One-string dual-encoder bench page

Open `guitar_control.html` in Chrome or Edge. Keep `bench.js` beside it. This is the dedicated page for the separate one-string bench firmware; it does not accept the original production firmware for movement or calibration writes.

Simplified Bowden page: Slide (Home, Fast & quiet preset, go to, jog, fret positions), Press (wind/unwind, Set neutral, press/release, one press depth for all frets), Pick, Song, Settings (all saved values, encoder diagnostics). The former per-fret press, fret sound test, movement tests and microphone tools are in ../work/removed-ui-2026-12-07/. Connecting, polling, inspecting diagnostics, or downloading diagnostics does not initiate a test or play a song.

## Connection contract

`BENCH` must return a `B` JSON line with `kind: "single-string-bowden"`, `protocol: 1`, a nonempty alphanumeric/underscore/hyphen boot ID, and finite uptime. The page requests `BENCHARM <bootId>` and waits for the exact response `OK bench armed <bootId>`. Only then does it request CFG/FRETS/SONGS/STATE. No move is replayed by this handshake.

Every movement, setting write or motor-enable command is sent as `BENCHDO <bootId> <original command>`, bound to the current verified boot. Read-only queries, STOP and motor-off remain raw, as does BENCHARM. The firmware must reject raw unsafe commands even if a previous bench page left its lease armed; this prevents the original control page from accidentally using the bench's old session. The central UI gate constructs this envelope immediately before writing, while existing command-owner and response parsing continue to use the original command. Caller-supplied envelopes and embedded newlines are refused.

Both BENCH and STATE must have arrived within two seconds before a movement/calibration/enable command may leave the page. Read-only queries, STOP and motor-off remain available before identity verification. READY, a changed boot ID, disconnect, or invalid identity invalidates current permission and aborts active browser runners. Tests require Home/neutral and valid firmware sensor references as well; a verified USB connection is not mechanical readiness.

If a BENCH reply reports `armed: false` after the page was armed, permission and prior STATE are invalidated even when the boot ID is unchanged. The old run is cancelled and the handshake is repeated; fresh STATE is required afterward. BENCH heartbeats remain allowed during every active browser test.

The firmware must independently enforce the bench session, sensor validity and motion guards. Client checks do not stop an unplugged cable or establish a physical safe-stop circuit. Firmware heartbeat timeout and interlocks remain necessary.

## Diagnostic display and tests

The top panel shows each encoder's reported commanded shaft coordinate, measured shaft coordinate, raw residual, certified stopped residual, sample age and validity. Slider values use mm-equivalent shaft travel; press values use shaft degrees. Unknown values display `unavailable`; measured zero is never used as a fallback. Raw moving error includes sample delay and is not labeled a time-aligned residual. Shaft sensors cannot independently detect downstream belt/rope slip, carriage clamp movement or finger force.

The normal long STATE payload is unchanged. BENCH polls every 400 ms; all STATE writes are spaced by at least 400 ms. During a running browser test, its own requests replace background STATE polling. These are browser-received summaries, not high-rate sensor acquisition. Firmware owns the faster checks and any bounded on-board statistics.

Both motion tests require fresh, healthy slide and press sensors/references. After each stopped action the runner requests a new BENCH record, rejects missing/nonfinite stopped errors and records both axes. Slider tolerance defaults to 1 mm; press tolerance defaults to 3.6 degrees. These are operator-adjustable test criteria, not claims about installed accuracy or universally safe limits. The fresh evidence must be no older than the confirming STATE on the same wrapping board-millisecond clock. Sensor age above 100 ms or unknown sensor age cannot pass the browser test. The home-switch return check remains separate.

Download received diagnostics retains up to 5,000 received BENCH summaries and 5,000 command/restart events, with a truncation flag, host-receipt timestamps, boot provenance, current settings/frets and last STATE. Board-declared sample times remain separate. The export never calls sparse browser telemetry an exact mechanical trace or a calibrated sound measurement.

## Verification

From this directory with Node installed:

```powershell
node --test tests/bench.test.cjs
```

Current result: 14 passed, 0 failed. It includes pure identity/freshness/reset/unknown/bounds tests, boot-bound command envelopes, same-boot lease loss, dual-axis stopped pass/fail tests, and a VM test against the actual page's central command transport. Existing production test fixtures need an explicit bench identity/session and dual-sensor fixture when reused against this isolated page.

Optional isolated browser verification:

```powershell
node tests/browser-smoke.cjs
```

This test uses installed Microsoft Edge by default (`CHROME_PATH` can override it), a disposable profile and localhost debugging. Every Web Serial and microphone API is mocked. It verifies full-page startup, identity/session ordering, an explicitly requested mock manual command, reboot without movement replay, wrong-firmware refusal, 390-pixel layout and zero microphone access. It passed with no runtime exceptions. Screenshots are in `tests/screenshots/` and show synthetic fixtures, not hardware measurements.

No real serial port, sensor, microphone or motor was accessed by these checks. Compilation and actual firmware/encoder integration are verified separately by the parent task.
