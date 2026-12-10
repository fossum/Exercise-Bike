# Serial Log Menu Design

## Intent & Why

Debugging the bike over Serial currently requires recompiling to toggle `ENABLE_POT_MOTOR_LOGS`, `ENABLE_BLE_PACKET_LOGS`, or `ENABLE_BLE_POLL_LOGS`, and unrelated logs flood the console. Adding a runtime modal menu on Serial lets the developer switch between Bluetooth logs, motor/potentiometer logs, both, or quiet mode on the fly.

## Goals, Non-Goals, Anti-Goals

- **Goals**:
  - Open a modal log menu from Serial (`m` or `?`) that pauses toggleable log output while open so the menu remains readable.
  - Independently toggle log categories at runtime:
    - `[1]` **BLE** (advertising/connection events, Echelon packet logs, FTMS/CPS/CSC logs)
    - `[2]` **BLE Polls** (Echelon `0xA0` keepalive poll packets)
    - `[3]` **Motor/Pot** (5Hz periodic pot/motor status stream and resistance level-change prints)
    - `[0]` **Mute all** toggleable categories
  - Close the menu (`m`, Enter `\r`/`\n`, or Esc) to resume logging with the updated settings.
  - Keep hard safety cutoffs, `[OTA]` alerts, and startup banner always enabled.
  - Preserve immediate motor emergency stop (`s`) even while the menu is open.
- **Non-Goals**:
  - Persisting log selections across reboots (RAM-only; no NVS/flash writes).
  - Changing BLE protocol behavior, OTA lockdown serial draining, or control loop timing.
- **Anti-Goals**:
  - Allowing `f` or `r` to accidentally move the motor while navigating the menu.
  - Blocking the 10ms motor control loop while the menu is open (menu handling is non-blocking, character-by-character).

## Constraints

- Existing compile-time macros (`ENABLE_BLE_PACKET_LOGS`, `ENABLE_BLE_POLL_LOGS`, `ENABLE_POT_MOTOR_LOGS`) remain as boot-time defaults so existing build overrides continue to work.
- During OTA lockdown (`wifiOta.isActive()`), Serial input continues to be drained/ignored as today.
- Menu state machine must be platform-independent C++17 so it can be unit-tested on PlatformIO `env:native`.

## Approaches Considered

1. **Shared `SerialLogMenu` module (Selected)** — A small platform-independent module (`include/serial_log_menu.h`, `src/serial_log_menu.cpp`) owns the toggle flags, modal `menuOpen` state, `shouldLog(LogCategory)`, and key handler. `main.cpp` and BLE wrappers check `shouldLog(...)` before printing, and `EchelonSession` checks a runtime poll-logging flag. Chosen because it provides a single source of truth for toggles and modal pause, matches the repo's testable-logic pattern, and cannot desync modules on menu open/close.
2. **Menu in `main.cpp` + per-class setters** — Avoids a new file, but requires manually syncing pause/resume and toggle flags across 3+ BLE objects and cannot be unit-tested on `env:native` because `main.cpp` is `#ifdef ARDUINO`.
3. **Logging macros / custom `Print` wrapper** — Centralizes formatting, but introduces unnecessary macro indirection and churn for ~15 call sites.

## Decided Behavior & UX

```text
--- Log Menu (press 'm' anytime) ---
  [1] BLE (connect, FTMS/CPS/CSC, packets) : ON
  [2] BLE Polls (0xA0 heartbeat)           : OFF
  [3] Motor/Pot (5Hz status & moves)       : OFF
  [0] Mute all toggleable logs
  (Safety cutoffs & [OTA] alerts stay always ON)
  Press 1/2/3/0 to toggle, Enter/Esc/'m' to resume (s = motor stop)
```

- **Opening**: Pressing `m` or `?` when closed opens the menu, sets `menuOpen = true` (pausing all toggleable logs), and prints the menu.
- **While open**:
  - `1`, `2`, `3` flip their respective category and reprint the menu with updated `ON`/`OFF` states.
  - `0` sets all three categories to `OFF` and reprints the menu.
  - `m`, `\r`, `\n`, or `\x1b` (Esc) closes the menu, resumes logging, and prints a one-line summary of active categories.
  - `s` passes through as a manual motor stop command for safety (closes or stays open cleanly — builder's call; recommended: passes `s` through to stop motor without requiring menu exit).
  - `f`, `r`, and unrecognized keys are ignored while the menu is open.
- **When closed**:
  - `f`, `r`, `s` behave as today (manual override; manual override log prints when `Motor/Pot` is enabled or as user-initiated feedback — builder's call, keeping manual override echo visible is helpful).
  - `m` or `?` opens the menu.
- **Boot defaults**: `ble = (ENABLE_BLE_PACKET_LOGS != 0)`, `blePolls = (ENABLE_BLE_POLL_LOGS != 0)`, `motor = (ENABLE_POT_MOTOR_LOGS != 0)`.
- **Startup banner**: Update the serial startup help line to mention `'m'` for the log menu.

## Left to the Builder

- Exact class/namespace naming and global accessor (e.g., `SerialLogMenu` instance in `serial_log_menu.h/.cpp` or passed by reference) so both `env:native` tests and Arduino modules stay clean.
- Whether toggling `BLE Polls` (`[2]`) works independently of `[1]` (recommended: yes, `BLE Polls` logs `0xA0` frames when enabled regardless of `[1]`, or gated as a sub-category — document the choice in tests).
- Handling `\r\n` pairs from serial monitors so CRLF on Enter doesn't trigger anything unexpected after closing.
- Native unit tests in `test/test_serial_log_menu/test_main.cpp` covering boot defaults, modal pause/resume, toggles, `0` mute-all, `s` pass-through, `f`/`r` suppression while open, and `EchelonSession` runtime poll logging.
