# Serial Log Menu Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add a runtime modal Serial log menu (`m` / `?`) with independent toggles for BLE, BLE Polls (`0xA0`), and Motor/Pot logs, while keeping safety cutoffs, OTA alerts, and emergency motor stop (`s`) always active.

**Architecture:** Introduce a platform-independent `SerialLogMenu` state machine (`include/serial_log_menu.h`, `src/serial_log_menu.cpp`) that owns runtime log flags, modal pause state, and single-character Serial input routing. Add runtime BLE/poll logging flags to `EchelonSession` and gate Arduino `Serial` prints in `main.cpp`, `ble_server_manager.cpp`, `echelon_ble.cpp`, and `fitness_ble.cpp` via `serialLogMenu().shouldLog(...)`.

**Tech Stack:** C++17, PlatformIO (Arduino / ESP32-S3 + `env:native`), Unity test framework (`pio test -e native`).

**Spec:** `docs/superpowers/specs/2026-12-09-serial-log-menu-design.md`

## Global Constraints

- Existing compile-time macros (`ENABLE_BLE_PACKET_LOGS`, `ENABLE_BLE_POLL_LOGS`, `ENABLE_POT_MOTOR_LOGS`) remain as boot-time defaults (RAM-only, no NVS/flash writes).
- Hard end-stop safety cutoffs, `[OTA]` alerts, and startup banner stay always ON regardless of toggles or modal menu state.
- During OTA lockdown (`wifiOta.isActive()`), Serial input continues to be drained and ignored.
- Menu handling is non-blocking (character-by-character) so the 10ms motor control loop is never stalled.
- Platform-independent logic must build and pass under `pio test -e native` with `-std=c++17 -Wall -Wextra`.

## Review Focus

1. **CRLF (`\r\n`) on Enter**: Terminals sending `\r\n` must close the menu once on `\r` and ignore the trailing `\n` without printing a second summary (pinned in Task 1).
2. **Digits `1`/`2`/`3`/`0` while menu is closed**: Must be ignored and never silently mutate toggle state outside modal menu mode (pinned in Task 1).
3. **Motor safety (`s` vs `f`/`r`) while menu is open**: `s` must pass through as `MotorStop` immediately, while `f` and `r` must be suppressed while the menu is open (pinned in Task 1).
4. **Independent `BLE Polls` (`[2]`) when `BLE` (`[1]`) is OFF**: Enabling `BLE Polls` with `BLE` off must still emit `0xA0` poll hex logs while suppressing non-poll BLE logs, and opening the menu must mute both (pinned in Task 2).
5. **Unexpected/invalid bytes & null output callback**: Unrecognized chars (`'x'`, `'\0'`) or a null `OutputFn` must not crash or corrupt menu state (pinned in Task 1).

---

### Task 1: `SerialLogMenu` core module and native unit tests

**Files:**
- Create: `include/serial_log_menu.h`
- Create: `src/serial_log_menu.cpp`
- Create: `test/test_serial_log_menu/test_main.cpp`

**Interfaces:**
- Consumes: Optional compile-time defaults `ENABLE_BLE_PACKET_LOGS` (default `1`), `ENABLE_BLE_POLL_LOGS` (default `0`), `ENABLE_POT_MOTOR_LOGS` (default `0`).
- Produces:
  - `enum class LogCategory : uint8_t { Always, Ble, BlePolls, Motor };`
  - `enum class SerialKeyAction : uint8_t { Consumed, MotorForward, MotorReverse, MotorStop, Ignored };`
  - `struct SerialLogDefaults { bool ble; bool blePolls; bool motor; };`
  - `class SerialLogMenu`:
    - `using OutputFn = std::function<void(const char* line)>;`
    - `explicit SerialLogMenu(SerialLogDefaults defaults = makeCompileTimeDefaults());`
    - `static SerialLogDefaults makeCompileTimeDefaults();`
    - `bool shouldLog(LogCategory category) const;`
    - `bool isEnabled(LogCategory category) const;`
    - `bool isMenuOpen() const;`
    - `SerialKeyAction handleChar(char c, const OutputFn& out = nullptr);`
    - `void printMenu(const OutputFn& out) const;`
    - `void printSummary(const OutputFn& out) const;`
  - `SerialLogMenu& serialLogMenu();`

- [ ] **Step 1: Write the failing unit tests in `test/test_serial_log_menu/test_main.cpp`**

Create `test/test_serial_log_menu/test_main.cpp` using Unity (`<unity.h>`) with tests covering:
- `test_boot_defaults_and_always_category`: `SerialLogMenu({true, false, false})` reports `shouldLog(Always) == true`, `shouldLog(Ble) == true`, `shouldLog(BlePolls) == false`, `shouldLog(Motor) == false`, `isMenuOpen() == false`.
- `test_open_menu_pauses_toggleable_logs_only`: `handleChar('m', capture)` (and separately `'?'`) returns `Consumed`, sets `isMenuOpen() == true`, prints menu header containing `Log Menu`, causes `shouldLog(Ble/BlePolls/Motor)` to return `false` while `shouldLog(Always)` stays `true` and `isEnabled(Ble)` stays `true`.
- `test_toggle_categories_and_mute_all_while_open`: While open, `'1'`, `'2'`, `'3'` each return `Consumed`, flip their respective `isEnabled(...)` flag, and reprint the menu; `'0'` sets all three to `false` and reprints the menu.
- `test_close_menu_keys_and_crlf`: Closing via `'m'`, `'\r'`, `'\n'`, or `'\x1b'` sets `isMenuOpen() == false`, resumes `shouldLog(...)` for enabled categories, and prints a one-line summary. Sending `'\r'` followed by `'\n'` emits only one summary line (trailing `'\n'` returns `Consumed` or `Ignored` with zero output).
- `test_motor_commands_when_closed_and_open`: When closed, `'f'` -> `MotorForward`, `'r'` -> `MotorReverse`, `'s'` -> `MotorStop`. When open, `'s'` -> `MotorStop` (passes through immediately), while `'f'` and `'r'` return `Consumed` (suppressed) and leave menu open.
- `test_digits_ignored_when_menu_closed`: When closed, `'1'`, `'2'`, `'3'`, `'0'` return `Ignored` and do not change any `isEnabled(...)` state.
- `test_unexpected_chars_and_null_output`: `'x'` and `'\0'` return `Ignored` when closed and `Consumed` when open without altering state; passing `nullptr` as `OutputFn` does not crash on open, toggle, or close.

- [ ] **Step 2: Run test to verify it fails**

Run: `pio test -e native -f test_serial_log_menu`
Expected: FAIL (compile error: `serial_log_menu.h: No such file or directory`).

- [ ] **Step 3: Implement `include/serial_log_menu.h` and `src/serial_log_menu.cpp`**

Implement the exact interface declared in the Interfaces block:
- Define fallback `#ifndef` defaults for `ENABLE_BLE_PACKET_LOGS` (`1`), `ENABLE_BLE_POLL_LOGS` (`0`), `ENABLE_POT_MOTOR_LOGS` (`0`) in `include/serial_log_menu.h` so every translation unit sees consistent defaults.
- `printMenu(out)` emits the menu layout from the spec showing live `ON`/`OFF` states for `[1] BLE`, `[2] BLE Polls`, `[3] Motor/Pot`, `[0] Mute all`, safety/OTA note, and key hint (`Press 1/2/3/0 to toggle, Enter/Esc/'m' to resume (s = motor stop)`).
- `printSummary(out)` emits a single line such as `[Logs] BLE: ON | BLE Polls: OFF | Motor/Pot: OFF`.
- Track `_ignoreNextLf` when `'\r'` closes the menu so a trailing `'\n'` from CRLF is swallowed without emitting a second summary.
- Implement `serialLogMenu()` returning a function-local `static SerialLogMenu instance(SerialLogMenu::makeCompileTimeDefaults());`.

- [ ] **Step 4: Run tests to verify they pass**

Run: `pio test -e native -f test_serial_log_menu`
Expected: PASS (all 7 tests pass with zero compiler warnings).

- [ ] **Step 5: Commit**

```bash
git add include/serial_log_menu.h src/serial_log_menu.cpp test/test_serial_log_menu/test_main.cpp
git commit -m "feat: add platform-independent SerialLogMenu module and unit tests"
```

---

### Task 2: Runtime BLE & poll log gating in BLE modules

**Files:**
- Modify: `include/echelon_ble.h:7-15,117-149`
- Modify: `src/echelon_ble.cpp:274-335,805-850,913-957`
- Modify: `src/fitness_ble.cpp:829-832,960-965`
- Modify: `src/ble_server_manager.cpp:260-266`
- Modify: `test/test_echelon_ble/test_main.cpp`

**Interfaces:**
- Consumes: `serialLogMenu()`, `LogCategory::Ble`, `LogCategory::BlePolls` from `include/serial_log_menu.h`.
- Produces:
  - `EchelonSession::setBleLoggingEnabled(bool enabled)` / `bool isBleLoggingEnabled() const`
  - `EchelonSession::setPollLoggingEnabled(bool enabled)` / `bool isPollLoggingEnabled() const`

- [ ] **Step 1: Write failing tests in `test/test_echelon_ble/test_main.cpp`**

Add two Unity tests to `test/test_echelon_ble/test_main.cpp` (registering them in `RUN_TEST`):
- `test_runtime_ble_logging_toggle`: Attach a capturing `LogFn` to `EchelonSession`. Send a valid `0xB1` resistance frame with `setBleLoggingEnabled(true)` and verify log lines are captured; then call `setBleLoggingEnabled(false)`, send another `0xB1` frame, and verify zero new log lines are emitted while the resistance callback still fires.
- `test_runtime_poll_logging_independent_of_ble`: Attach a capturing `LogFn` to `EchelonSession`. Set `setBleLoggingEnabled(false)` and `setPollLoggingEnabled(true)`. Send a valid `0xA0` poll frame (`F0 A0 01 00 91` or built via `buildCmd1(0xA0, 0x00, frame)`) and verify 1 hex log line is captured. Send a `0xB1` frame and verify it emits 0 log lines. Then set `setPollLoggingEnabled(false)` and send another `0xA0` frame and verify 0 log lines are captured.

- [ ] **Step 2: Run test to verify it fails**

Run: `pio test -e native -f test_echelon_ble`
Expected: FAIL (compile error: `EchelonSession` has no member `setBleLoggingEnabled` / `setPollLoggingEnabled`).

- [ ] **Step 3: Implement runtime log gating in `EchelonSession` and Arduino BLE wrappers**

- In `include/echelon_ble.h`:
  - Add `void setBleLoggingEnabled(bool enabled) { _bleLoggingEnabled = enabled; }`, `bool isBleLoggingEnabled() const { return _bleLoggingEnabled; }`, `void setPollLoggingEnabled(bool enabled) { _pollLoggingEnabled = enabled; }`, `bool isPollLoggingEnabled() const { return _pollLoggingEnabled; }` to `EchelonSession`.
  - Add private bools `_bleLoggingEnabled = (ENABLE_BLE_PACKET_LOGS != 0);` and `_pollLoggingEnabled = (ENABLE_BLE_POLL_LOGS != 0);`.
- In `src/echelon_ble.cpp`:
  - In `EchelonSession::emitLog`: return early if `!_bleLoggingEnabled`.
  - In `EchelonSession::emitHexLog`: remove `#if ENABLE_BLE_PACKET_LOGS` guard so runtime toggling works regardless of boot default; pass or check enablement at call sites (`cmd == 0xA0` checks `_pollLoggingEnabled`, all other `emitHexLog` calls check `_bleLoggingEnabled`).
  - Under `#ifdef ARDUINO`, include `"serial_log_menu.h"`:
    - In `EchelonBLE` `ResponseFn` and `NotifyFn`: replace `#if ENABLE_BLE_PACKET_LOGS` with `if (serialLogMenu().shouldLog(LogCategory::Ble))`.
    - In `EchelonBLE::update`: gate `[BLE] Disconnected...`, `[BLE] Connected!`, `[BLE RX WARN]`, and `[BLE TX WARN]` with `serialLogMenu().shouldLog(LogCategory::Ble)`. Before draining the RX queue and calling `_session.tick(...)`, sync `_session.setBleLoggingEnabled(serialLogMenu().shouldLog(LogCategory::Ble))` and `_session.setPollLoggingEnabled(serialLogMenu().shouldLog(LogCategory::BlePolls))`.
- In `src/fitness_ble.cpp` (under `#ifdef ARDUINO`):
  - Include `"serial_log_menu.h"`.
  - Gate `transports.logLine` and `[FTMS WARN]` in `FitnessBLE::update()` with `if (serialLogMenu().shouldLog(LogCategory::Ble))`.
- In `src/ble_server_manager.cpp` (under `#ifdef ARDUINO`):
  - Include `"serial_log_menu.h"`.
  - Gate `[BLE] Advertising restarted...` in `BleServerManager::update()` with `if (serialLogMenu().shouldLog(LogCategory::Ble))`.

- [ ] **Step 4: Run native tests to verify they pass**

Run: `pio test -e native -f test_echelon_ble`
Expected: PASS (all existing + 2 new tests pass).

- [ ] **Step 5: Commit**

```bash
git add include/echelon_ble.h src/echelon_ble.cpp src/fitness_ble.cpp src/ble_server_manager.cpp test/test_echelon_ble/test_main.cpp
git commit -m "feat: gate BLE and poll logs via SerialLogMenu runtime flags"
```

---

### Task 3: Wire `SerialLogMenu` into `src/main.cpp` and verify all tests + firmware build

**Files:**
- Modify: `src/main.cpp:1-35,70-77,218-235,288-350`

**Interfaces:**
- Consumes: `serialLogMenu()`, `LogCategory::Motor`, `SerialKeyAction` from `include/serial_log_menu.h`.
- Produces: Complete runtime Serial log menu in firmware.

- [ ] **Step 1: Update `src/main.cpp` to integrate `SerialLogMenu`**

- Include `"serial_log_menu.h"` (defining `ENABLE_POT_MOTOR_LOGS` before or relying on `serial_log_menu.h`'s `#ifndef` default `0` so `-DENABLE_POT_MOTOR_LOGS=1` build flags still work identically).
- Remove `#if ENABLE_POT_MOTOR_LOGS` guards around `uint32_t lastPrintMs = 0;` and the 200ms periodic pot/motor status block; instead gate the 200ms `Serial.printf(...)` with `if (serialLogMenu().shouldLog(LogCategory::Motor))`.
- Gate `Serial.printf("Resistance Level: %2d / 32  |  Target ADC: %4d\n", ...)` on `if (serialLogMenu().shouldLog(LogCategory::Motor))`.
- Keep hard safety cutoff messages (`Reached MAX/MIN safe limit! Stopping.`), `[OTA]` messages, and startup banner unconditional.
- In `setup()`:
  - Update the help line to: `"Turn encoder to set level (1-32), send 'f'/'r'/'s' for manual override, or 'm' for log menu."`
  - Replace the `#if !ENABLE_POT_MOTOR_LOGS` muted line with `serialLogMenu().printSummary([](const char* line) { Serial.println(line); });`.
- In `loop()` step 6 (`if (Serial.available() > 0)`):
  - Drain available characters or process `char c = static_cast<char>(Serial.read());` through `SerialKeyAction action = serialLogMenu().handleChar(c, [](const char* line) { Serial.println(line); });`.
  - Map `MotorForward` -> `'f'`, `MotorReverse` -> `'r'`, `MotorStop` -> `'s'` and run the existing manual override logic (printing `Manual override: '%c'`).
  - Leave OTA lockdown serial draining (`while (Serial.available() > 0) Serial.read();`) unchanged.

- [ ] **Step 2: Run full native unit test suite**

Run: `pio test -e native`
Expected: PASS (every test suite in `test/` passes).

- [ ] **Step 3: Build ESP32-S3 firmware to verify Arduino/ESP32 compilation**

Run: `pio run -e seeed_xiao_esp32s3`
Expected: `[SUCCESS]` with zero errors.

- [ ] **Step 4: Commit**

```bash
git add src/main.cpp
git commit -m "feat: wire modal SerialLogMenu into main loop and motor logs"
```
