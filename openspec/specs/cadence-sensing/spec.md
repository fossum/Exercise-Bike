# cadence-sensing Specification

## Purpose

Tracks crank revolutions and instantaneous cadence (RPM) from an active-low reed switch sensor using ISR-safe spinlock synchronization, reed-bounce filtering, stop-timeout latching, and deterministic clock injection for host unit tests.

## Requirements

### Requirement: Two-pulse cadence calculation and reed-switch debounce
The cadence sensor SHALL configure its input pin with an internal pull-up and `FALLING`-edge interrupt, count the initial pulse as `1` revolution while reporting `0 RPM` until a second valid pulse arrives, ignore any subsequent pulse with `dtMs == 0` or `dtMs < debounceMs` (default `240 ms`), compute rounded integer RPM `(60000 + dtMs / 2) / dtMs`, and clamp reported RPM to `250 RPM`.

#### Scenario: Priming on first pulse and computing RPM on second pulse
- **WHEN** the first reed-switch pulse arrives at `t = 0 ms` and a second pulse arrives at `t = 1000 ms`
- **THEN** the sensor reports `0 RPM` and `1` revolution after the first pulse, and `60 RPM` and `2` revolutions after the second pulse

#### Scenario: Filtering reed-switch contact and release bounce
- **WHEN** a valid pulse is recorded at `t = 2000 ms` and a bounce edge arrives at `t = 2180 ms` (`dtMs = 180 ms < 240 ms`)
- **THEN** the bounce edge is ignored without changing RPM or incrementing revolutions

### Requirement: Stop timeout and timer-rollover latching
The cadence sensor SHALL return `0 RPM` once `(nowMs - lastPulseMs) > stopTimeoutMs` (default `3000 ms`) and latch the stopped state so 32-bit `millis()` wraparound (~49.7 days) cannot replay stale RPM or treat a lone future pulse as a two-pulse interval.

#### Scenario: Expiring to zero RPM after stop timeout
- **WHEN** the rider stops pedaling after a `100 RPM` pulse at `t = 1600 ms`
- **THEN** `getRpm(4600)` returns `100 RPM`, `getRpm(4601)` returns `0 RPM` and latches the stopped state, and the next isolated pulse primes a new interval at `0 RPM`

### Requirement: Preemption-safe atomic cadence snapshots
The cadence sensor SHALL synchronize ISR and task accesses with a critical section, sample `millis()` inside the critical section (and guard against sub-second backward clock skew when an explicit `nowMs` is passed), and expose `getSnapshot()` returning a consistent `{rpm, revolutions, lastPulseMs, hasPulse}` snapshot where `lastPulseMs` records the millisecond timestamp of the most recent accepted crank pulse (preserved across stop-timeout expiration so downstream BLE CSC/CPS clients observe a stable Last Crank Event Time while stationary) and `hasPulse` indicates whether an active non-timed-out pulse interval is present.

#### Scenario: ISR pulse arriving across a 1 ms tick boundary
- **WHEN** an explicit `nowMs` was sampled 1 ms before an ISR updated `_lastPulseMs` (`_lastPulseMs == nowMs + 1`)
- **THEN** `getRpm(nowMs)` returns the active `_instantRpm` rather than underflowing unsigned `uint32_t` to `0 RPM`

#### Scenario: Snapshot exposes last accepted pulse timestamp before and after stop timeout
- **WHEN** a valid crank pulse is recorded at `t = 4000 ms` and `getSnapshot(8000)` is called after the `3000 ms` stop timeout elapses
- **THEN** the snapshot returns `rpm == 0`, preserves `revolutions` and `lastPulseMs == 4000`, and reports `hasPulse == false`
