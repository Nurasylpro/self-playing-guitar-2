# Dual AS5600 bench acquisition and diagnostic tracker

These two headers are isolated components for the one-string bench. They never emit motor steps, rewrite pulse counters, burn sensor OTP, or perform catch-up correction. The portable tracker is intentionally an **operational diagnostic**, not a commissioned closed-loop controller or physical safety certificate.

## Integration

Copy `bench_encoder_core.h` and `bench_as5600.h` beside the bench sketch. `bench_as5600.h` uses the installed Arduino-ESP32 3.3.12 `TwoWire` interface and `esp_timer_get_time()`. Use the existing global `Wire` for the press encoder and one second `TwoWire(1)` instance for the slider. Each bus has one fixed-address 0x36 AS5600. Do not create a third wrapper owning an already-used hardware bus.

```cpp
TwoWire slideWire(1);
benchenc::As5600Bus pressBus(Wire), slideBus(slideWire);

// Setup; check both returned booleans before permitting movement.
bool pressBusOk = pressBus.begin(21, 22, 400000, 2);
bool slideBusOk = slideBus.begin(16, 17, 400000, 2);
```

If another setup routine has already initialized `Wire`, omit the repeated `pressBus.begin()` and set its bounded timeout once in that owning routine. `As5600Bus::read()` itself does not initialize or reconfigure a bus. The adapter performs a pointer write to 0x0B followed by a repeated-start read of three bytes: STATUS, RAW ANGLE high, RAW ANGLE low. It records actual transaction begin/end times and transport failure codes. It neither writes sensor configuration registers nor performs automatic bus recovery during a move. Code 0xFE means local pointer-write failure, 0xFD a short/unavailable reply, 0xFC invalid byte reads; other nonzero codes preserve `Wire.endTransmission()` results.

Wire timeouts are in milliseconds. A 2 ms configured timeout is **not a proven hard real-time wall-clock maximum**: task scheduling, locks and the peripheral implementation also matter. Keep both buses owned by one acquisition routine, run the pulse feeder before/after reads, measure loop/read service gaps, and stop on an excessive actual read duration. Never print diagnostics inside the read function or an interrupt. Polling cadence, queue depth and UART load require validation in the complete bench firmware.

Construct one `benchenc::Tracker` per shaft using a `Config` whose velocity/acceleration bounds are in **motor degrees**, not mm. For an 80 mm/revolution slide, `degrees = mm * 360/80`. For the press, the command stream already converts to shaft degrees. Bounds must cover credible physical movement, including disturbances; a configured command maximum alone is not a certified physical bound. Do not silently raise them whenever a test fails. `jumpAllowanceDeg` is a diagnostic jump allowance, not absolute sensor accuracy.

Each poll:

1. Call `read()` on each sensor and immediately pass the result to its `Tracker::update(reading, nowUs)`.
2. Use `state().reading` for actual raw angle, magnet bits, timing and transport evidence. `state().nominalTimeUs` is only the transaction midpoint, **not** a calibrated physical measurement timestamp.
3. A sample gap, aliasable half-turn, implausible increment, bad magnet, read failure, bad timestamp or stale payload revokes the reference and changes its generation. A later good read restores raw acquisition, not the unknown turn count or reference. Do not reuse previously displayed angles as fresh samples.
4. Complete a physical Home/Neutral procedure and wait for the emitted command stream to stop and settle. Only then call `establishReference(commandDeg, nowUs, true, optionalPhysicalBoundDeg)`. The boolean is a statement by the owning state machine, not a UI toggle. The method still rejects missing/stale/invalid samples. Use `configure()` when sign/scaling assumptions change; this revokes the old reference.
5. During motion, any difference against a current pulse count is **unaligned diagnostic data**. Sensor lag and queued-versus-emitted position make it unsuitable as precise instantaneous error or proof of missed steps. The tracker supplies no moving-error hard-stop policy or active correction.
6. At rest, call `errorAtRest(commandDeg, emittedStoppedSinceUs, nowUs, settleUs, true)`. `emittedStoppedSinceUs` must come from actual completed emission, not enqueue time or queue tail. The command coordinate must match the reference. A usable diagnostic requires a fresh reading captured after the stop/settle interval. The residual is commanded minus measured shaft degrees. Convert to mm only with the actual transmission scale.

`direction` is +1 or -1 and multiplies sensor rotation into command polarity. Calibrate it with a deliberate small move and return check; do not infer it from a large high-speed run. Homing or re-neutralizing changes reference generations. Driver-off/manual movement, sensor loss, polarity or mechanics changes require explicit reference invalidation/recovery. Shaft encoders cannot observe a loose pulley, belt slip, rope stretch, actual finger pressure or downstream carriage motion.

## Unknown uncertainty stays unknown

`sensorErrorBoundDeg` and `sensorLagBoundUs` default to NaN. Operational raw tracking remains possible, but `unwrapBoundCertified` stays false, and `RestError::uncertaintyKnown` stays false. Numerical zero is never auto-filled as a measured bound. A hard gap/jump guard in this mode is an operational alarm under configured assumptions, not a proof that an unknown delayed trace could never alias.

To report a quantified relative-position bound, supply measured applicable sensor and lag bounds plus the physical-reference procedure bound. The result retains error in the stored reference sample **and** the current sample, with quantization and the reference-procedure contribution. Re-referencing replaces, rather than accumulates, the old reference terms. This does not estimate plant state or establish physical stability.

The reference procedure must hold the mechanism through the relevant reading interval; the reference call's wall-clock time does not turn an older sample into a current one. For `errorAtRest`, the owner must also ensure the mechanism remained stopped through capture. Unknown internal lag remains explicitly unqualified. When a lag bound is supplied, the method additionally requires the earliest possible sample time to follow stop+settle.

## Wiring and primary documentation

For the confirmed new slide sensor: SDA to GPIO16, SCL to GPIO17, common ground; retain the press bus SDA21/SCL22. Tie DIR to GND for a fixed polarity and perform software sign calibration. These assignments assume the confirmed classic ESP-WROOM-32 board and free GPIO16/17. SDA/SCL pullups must use ESP32-compatible 3.3 V logic. Confirm the breakout's power pin/schematic; the bare AS5600 IC's separate VDD5V and VDD3V3 instructions are not a generic breakout wiring diagram.

The [manufacturer-authored AS5600 datasheet](https://s3.amazonaws.com/snapeda/datasheet/AS5600_Ams_AG.pdf) was inspected as a mirror of revision v1-06, 2018-06-20; the official ams URL was inaccessible. It documents fixed address 0x36, STATUS bits, raw-angle registers and sequential read behavior, DIR polarity, power modes and sensor filtering. The [official Arduino-ESP32 I2C documentation](https://docs.espressif.com/projects/arduino-esp32/en/latest/libraries/i2c.html) documents configurable hardware bus pins and millisecond timeout. The installed 3.3.12 `Wire.h` API was checked directly. No OTP programming is needed.

## Software verification

Run `test.ps1` from this folder, or invoke it by full path. Its compiler defaults to `C:\msys64\ucrt64\bin\g++.exe`; `-Compiler` can supply another compatible compiler. It compiles with C++17 and warnings-as-errors, creating only ignored `.build` outputs.

Observed result: **22 portable tracker tests and 8 adapter stub tests passed**. Coverage includes both wrap directions; 4,000 deterministic wrapped samples; reference generations and independent axes; gaps, aliasing, jump, transport, magnet and timing failures; stopped-emitted gating; unknown/retained reference uncertainty; bus initialization; combined transaction register order; short/error replies; independent buses; and no sensor-configuration writes.

Adapter tests use stub `Wire`/clock APIs. They are not an ESP32 build or physical I2C test. The complete bench firmware must also compile on the pinned core and be commissioned on the actual machine. No hardware, motor, encoder, microphone or production firmware was modified or exercised for these component tests.
