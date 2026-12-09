# Independent review: one-string encoder/runtime guards

Scope: read-only review of assembled `work/single-string-bench/firmware/guitar_robot/bench_runtime.h`, relevant controller call sites, and serial/persistence wrapper. No root-stage, production or installed-library edits were made by this reviewer. The parent is responsible for the complete ESP32 build and full native integration tests.

## Corrected findings

1. **Rejected Home changed state before preconditions.** `cmdHome()` originally called the Home-start hook before checking an enabled motor and an idle mechanism. The hook cleared faults, reset direction and invalidated the slide reference even when Home was then rejected. The hook now follows those preconditions. Two actual-source harness cases verify rejected busy/disabled Home preserves fault, reference and direction.
2. **Recovered raw press readings could bypass lost neutral reference.** An idle press read failure invalidated `encValid`, but `neutral` could remain true. After raw acquisition recovered, ordinary move readiness could pass despite the missing press reference. The guard now requires both neutral and valid encoder reference; failed acquisition also revokes neutral/correction permission. The retained harness verifies recovered raw health alone cannot permit the guarded movement.
3. **Warm Home could use the old press-neutral transform.** Home-following originally required homed/neutral/enabled but omitted `encValid`. An actual-source counterexample returned `homeFollow=1` after press-reference loss. It was reproduced with a nonzero failing exit before the fix. The final guard also requires a valid encoder reference; the same counterexample now returns zero and exits successfully.
4. **Lease and actuator coverage.** Source review identified that the heartbeat condition originally excluded a manually moving servo and did not revoke arming while idle. Current code includes `pick.isRunning()` and expires the lease while idle as well. The parent additionally added authenticated per-command envelopes to prevent ordinary control-page mutation commands from reusing a previous arming state. These changes were inspected here; full command-path/lease integration testing belongs to the parent's native harness.

## Retained executable guard check

```powershell
& '.\work\single-string-bench-components\encoder\review-guards.ps1'
```

The runner extracts **actual current function source** for the Home hook, Home command and readiness helpers into a minimal stubbed context. It does not substitute rewritten function implementations. It prints:

```text
rejected busy HOME preserves fault/reference/direction: 1
rejected disabled-motor HOME preserves fault/reference/direction: 1
manual motion guard after press reference loss, raw reads recovered, permitted: 0
HOME after lost press reference uses old neutral following: 0
```

Observed final exit code: 0. Compilation uses C++17 with `-Wall -Wextra -Wpedantic -Werror`. This checks the exact guard/call-order defects; it is not an end-to-end motor/sensor test. A root source-interface change can require extending the harness stubs while preserving extraction of the actual functions.

## Other reviewed boundaries

- Post-Home slide reference uses an additional read after emitted motion has ended and the configured rest interval elapsed. It does not silently reinterpret an in-motion raw sample as the physical Home point.
- The combined STATUS/RAWANGLE acquisition checks transport and magnet status. A later successful read restores acquisition, not the lost multi-turn/neutral reference.
- Moving raw residuals remain labelled unaligned diagnostics. Stopped residuals require a post-stop sample/settle interval. Unknown sensor accuracy and latency remain unqualified.
- Startup code leaves stepper enable outputs disabled and initial picker PWM duty zero. Explicit enable still cannot independently prove the physical servo's starting position.
- Fault trace collection stops overwriting on fault; sustained idle no longer continuously overwrites the useful movement tail. Exported measurements use explicit unknown values rather than a fake measured zero.
- Separate Preferences namespaces prevent calibration writes from reaching production namespaces. The serial wrapper drops an entire oversize write rather than blocking; its saturated/partial/wrapped behavior has 16 additional tests.

## Practical limits

No physical testing or measured operating limit follows from this review. Shaft encoders cannot observe downstream belt/pulley/rope slip. I2C transaction midpoint is not a known physical sample time. Servo completion is modelled, not measured. A driver current cannot be inferred from the supplied 2.5 V Vref alone. The serial queue's available-space check assumes one UART writer; formatting still consumes CPU time. Fault recovery, source-clock behavior and physical stop/hold energy must be commissioned on the actual rig.

The press tracker feeds an existing legacy neutral-coordinate transform. The final assembled runtime adds `benchPressReferenceGeneration` to the exported press generation, resolving the earlier diagnostic caveat about legacy neutral-reference revisions. These identifiers remain operational reference metadata, not physical accuracy certificates.
