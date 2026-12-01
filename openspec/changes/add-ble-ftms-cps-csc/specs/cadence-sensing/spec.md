# Spec Delta

## MODIFIED Requirements

### Requirement: Preemption-safe atomic cadence snapshots
The cadence sensor SHALL synchronize ISR and task accesses with a critical section, sample `millis()` inside the critical section (and guard against sub-second backward clock skew when an explicit `nowMs` is passed), and expose `getSnapshot()` returning a consistent `{rpm, revolutions, lastPulseMs, hasPulse}` snapshot where `lastPulseMs` records the millisecond timestamp of the most recent accepted crank pulse (preserved across stop-timeout expiration so downstream BLE CSC/CPS clients observe a stable Last Crank Event Time while stationary) and `hasPulse` indicates whether an active non-timed-out pulse interval is present.

#### Scenario: ISR pulse arriving across a 1 ms tick boundary
- **WHEN** an explicit `nowMs` was sampled 1 ms before an ISR updated `_lastPulseMs` (`_lastPulseMs == nowMs + 1`)
- **THEN** `getRpm(nowMs)` returns the active `_instantRpm` rather than underflowing unsigned `uint32_t` to `0 RPM`

#### Scenario: Snapshot exposes last accepted pulse timestamp before and after stop timeout
- **WHEN** a valid crank pulse is recorded at `t = 4000 ms` and `getSnapshot(8000)` is called after the `3000 ms` stop timeout elapses
- **THEN** the snapshot returns `rpm == 0`, preserves `revolutions` and `lastPulseMs == 4000`, and reports `hasPulse == false`
