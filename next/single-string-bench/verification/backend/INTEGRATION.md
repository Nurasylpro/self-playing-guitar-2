# One-string backend audit and integration candidate

Only this audit folder was written. The production guitar tree and installed library were read-only references.

## Delivered copies

`pulse_engine.cpp` and `pulse_engine.h` are copies of the actual current two-axis adapter, with two small changes:

1. Non-serial instrumentation via `pulses::diagnostics()` and idle-only `pulses::resetDiagnostics()`.
2. A stop-timeout guard: if either hardware axis still reports running after the bounded 250 ms drain attempt, retain a fault and do not rebase live queue positions.

The original waveform model, direction setup, counter routing, FastAccelStepper/FasTimed executor and motor limits were retained. No automatic feedback correction or performance claim was added.

## Metrics contract

`feedCalls`, `maxServiceGapUs` and `maxFeedRuntimeUs` measure the actual call path into the timed feeder. A feed error that enters a bounded stop is included in runtime. `elapsedMoveUs` is wall elapsed time for the active/last move; `acceptedThroughUs` is the model timestamp through which waypoints have been accepted by FasTimed. Those are **not** a measured peripheral commitment horizon or shaft progress. `acceptedChunks`, `totalChunks` and `queueEntries[2]` aid diagnosis. `stopTimedOut` remains historical until an explicit idle reset. Microsecond differences use unsigned 32-bit arithmetic and assume each move/service interval is shorter than one wrap period.

Diagnostics formatting and UART sending do not belong inside this module. Call it from one owning task, as the existing adapter expects. Added feed instrumentation reads the microsecond clock twice per call and does not allocate or print. Concurrent unsynchronized `snapshot`, `start`, `stop` or diagnostics calls from multiple tasks were not introduced or validated.

## Verification actually run

Run from any folder:

```powershell
& 'C:\Users\nuamy\Documents\Codex\2026-12-01\i-want-you-to-write-code\work\single-string-bench-audit\test-backend.ps1'
```

The original actual-adapter host test independently passed, using the installed real FasTimed implementation plus finite-queue/GPIO doubles. The copied adapter passes the same 40 direction/profile/distance combinations, stop/recovery, physical pulse totals in the simulation, peripheral-drain completion, and unexpected-home guards. Added checks pass for an injected 100,000 us feeder gap, idle-only reset, and a stubborn-peripheral stop timeout. The tests recorded 6,217 feeder calls across the inherited matrix and 100,000 us maximum service gap from deliberate starvation injection.

A red-before-fix reproduction was also run: `pulse_engine_old_stop.cpp` restores the old unconditional stop fault clearing and missing still-running guard; `backend_old_stop_test.cpp` failed at the required fault assertion after the simulated stop deadline. The fixed copy passes. This fault injection proves the software guard path; it does not prove the physical machine ever experienced that failure.

## Integration recommendations

- Keep feeding before/after each bounded I2C transaction; log the **observed maximum** gap. The current model already faults on genuine starvation, and a longer buffer does not establish unlimited service margin.
- Retain a bounded timestamped trace in RAM at encoder rate. Send slower summaries without blocking: format into a fixed buffer, require `Serial.availableForWrite()` to fit the whole frame, otherwise count/drop that frame. Export the detailed trace only while idle. Do not turn 250 Hz dual-encoder ASCII into a new UART bottleneck.
- A 115200-baud 8N1 link carries at most approximately 11,520 payload bytes/s before protocol overhead. Two-axis trace frames of 80 bytes at 250 Hz require 20,000 bytes/s, so an indefinitely growing backlog is mathematically unavoidable at that format/rate. TX RAM alone cannot fix this.
- Log boot/reset reason, reset/session identity, command sequence, commanded enable states, feeder gaps, last waypoint/cause, both raw encoder statuses/timestamps, homing/neutral reference identity and faults. Logical enable does not measure driver supply/current or holding torque.
- A shaft encoder cannot observe all belt, pulley, rope, carriage or contact faults. Distinguish electrical pulse counts, shaft angle and actual mechanism location.
- Current counter attachment depends on private PCNT handle structure layouts and manual GPIO routing. The pinned classic SDK exposes public output-loopback PCNT configuration, but switching that routing still needs on-board confirmation; this candidate deliberately preserves it.

Primary references: [ESP-IDF UART driver](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/uart.html), [FastAccelStepper original project](https://github.com/gin66/FastAccelStepper). The installed modified source tree, not the upstream version label, supplied the tested FasTimed implementation. The pinned SDK header `esp32-libs/3.3.12/include/esp_driver_pcnt/include/driver/pulse_cnt.h` documents public PCNT input/output loopback flags and preserving existing output configuration.

## Scope limits

No encoder, motor, board or serial connection was operated. The user's intermittent physical non-movement remains unreproduced. No loaded maximum speed/acceleration, sensor delay, driver waveform, actual stop distance or correction stability was measured. ESP32 compilation remains the integrating coordinator's next check; native tests do not exercise the real PCNT private-layout branch.
