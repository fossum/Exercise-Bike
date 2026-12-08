# Design

## Context

See `proposal.md` for motivation and scope, and `specs/screen-power-control/spec.md` and `specs/controller-pcb/spec.md` for normative requirements.

Current verified hardware and firmware constraints:
- **Main Controller Carrier PCB (`hardware/echelon_ex5s_controller/`)**: Board outline is `78.5 mm × 54.5 mm` (`95, 65` to `173.5, 119.5`), containing `U1` (`ESP32-C6-DevKitC-1`), `U2` (`Adafruit_TB6612`), `J1` (`1×9` bike harness; Pin 8 = `+12V_RAW`, Pin 9 = `GND`), `J2` (`1×3` encoder), `J3` (`1×4` pluggable 5V regulator socket), `JP1` (3-pin regulator bridge), and `C5`–`C9`. Reverse-polarity Schottky diode `D1` (`1N5822RLG`) lives on the standalone `ap63300_5v_breakout` board, so `+12V_RAW` on the carrier is directly connected from `J1` Pin 8 to `J3` Pin 1.
- **Pre-existing spec RefDes note**: `openspec/specs/controller-pcb/spec.md` predates the `refactor-breakout-4pin-regulator-interface` change and still refers to `ESP32-C6-DevKitC-1` as `U2` and `TB6612` as `U3`, whereas the actual KiCad schematic/PCB, `hardware/BOM.csv`, `docs/hardware_design.md`, and `openspec/specs/power-regulation/spec.md` use `U1` (`ESP32-C6-DevKitC-1`) and `U2` (`TB6612FNG`). The `controller-pcb` delta spec in this change aligns the modified GPIO assignment requirement to `U1` without altering unrelated legacy sections.
- **ESP32-C6 GPIO availability (`include/pins.h`, `ESP32-C6-DevKitC-1.kicad_mod`)**: Assigned GPIOs are `2` (`POT_PIN`), `4` (`CADENCE_PIN`), `5` (`ENC_PIN_B`), `6` (`ENC_PIN_A`), `7` (`PIN_STBY`), `10` (`FRAME_LED_PIN`, firmware-only today), `19` (`PIN_AIN2`), `20` (`PIN_AIN1`), and `21` (`PIN_PWM`). Reserved pins are `GPIO 8` (onboard RGB LED), `GPIO 12/13` (native USB Serial/JTAG), `GPIO 9/15` (boot strapping), and `GPIO 16/17` (UART0).
- **Existing standby logic (`include/frame_led.h`, `src/main.cpp`)**: Standby detection currently lives only inside `FrameLed` with a `60000 ms` (`60 s`) timeout. Cutting power to the bike's Android display after `60 s` would force a full OS reboot on every brief pause, so screen power needs an independent, longer timeout while sharing the same activity/wake events.
- **Native host test pattern (`platformio.ini`, `test/test_frame_led/`)**: Pure C++ drivers inject hardware writer callbacks (`PinModeFn`, `DigitalWriteFn`/`AnalogWriteFn`) so `[env:native]` (`-std=c++17`) runs deterministic Unity tests without Arduino headers.

## Goals / Non-Goals

**Goals:**
- Provide a clean, silent, solid-ground high-side `12 V` load switch on the carrier PCB capable of `3 A` continuous output with soft-start inrush limiting, inductive turn-off clamping, and deterministic OFF behavior while `ESP32-C6` is resetting.
- Break out the switched `12 V` rail on a 2-pin `2.54 mm` pitch JST-compatible vertical connector (`J4`) matching the carrier's existing `2.54 mm` header convention.
- Provide a standalone, host-testable `ScreenPower` firmware module with a configurable extended standby timeout (default `10 min`) decoupled from `FrameLed`'s `60 s` breathing standby.
- Keep `main.cpp` integration clean and non-blocking across both normal operation and Wi-Fi OTA lockdown.

**Non-Goals:**
- Modifying the standalone `ap63300_5v_breakout` board (`hardware/ap63300_breakout/`).
- Overcurrent eFuse / programmable current sensing on the `12 V` rail (the bike's `12 V` power brick provides primary supply limiting, and `Q1` provides generous `> 3×` continuous current margin).
- Adding NVS persistence or a custom BLE GATT characteristic to configure or override screen power.
- Soft-shutdown signaling to the Android tablet over USB/ADB prior to cutting `12 V` power.

## Decisions

### 1. Switched 12V Connector (`J4`) on 2.54 mm Pitch
- **Decision**: Add `J4` as a 2-pin `2.54 mm` (`0.1"`) pitch vertical JST-compatible connector (`Pin 1 = +12V_SCREEN`, `Pin 2 = GND`) with clear `+12V` and `GND` silkscreen polarity markings, rated for `3 A` continuous current.
- **Rationale**: Matches the user's request ("JST connector on a 2.54 pitch") and stays consistent with `J1` (`1×9`) and `J2` (`1×3`) on the carrier PCB, which use `2.54 mm` pitch vertical headers to mate with the bike's `2.50 mm`-pitch JST-XH harnesses. Across 2 pins, the `0.04 mm` cumulative pitch difference (`2.54 mm` vs `2.50 mm`) fits cleanly into standard 2-pin JST-XH housings and also accepts standard `0.1"` headers/housings.
- **Alternatives considered**:
  - `2.50 mm` JST-XH footprint (`JST_XH_B2B-XH-A_1x02_P2.50mm_Vertical`): rejected per user preference for `2.54 mm` pitch consistency across the carrier headers.
  - `5.08 mm` screw terminal block: rejected because the user prefers a JST-compatible 2-pin connector.

### 2. High-Side P-MOSFET + Low-Side N-MOSFET Soft-Start Circuit (`Q1`, `Q2`, `R4`–`R7`, `C12`, `D3`)
- **Decision**: Implement the `12 V` switch on the carrier PCB using a high-side SO-8 P-channel MOSFET (`Q1`: Vishay `SI4435DDY-T1-GE3`, alt `FDS6679AZ`) driven by a low-side logic-level SOT-23 N-channel MOSFET (`Q2`: Diodes Inc. `BSS138-7-F`), with soft-start RC gate shaping, boot-off pull-down, and inductive catch diode:

```text
                       +12V_RAW (from J1 Pin 8, >= 1.5mm copper pour)
                          |
              +-----------+--------------------+
              |                                |
          [ R4: 100k ]                       [ S ] (Pins 1-3)
              |                                |
              +----[ C12: 100nF 50V ]----------+  Q1: SI4435DDY-T1-GE3 (SO-8)
              |                                |      (-30V, 11.4A, <=24mOhm, Vgs=+-20V)
              +----[ G ] (Pin 4)---------------+
              |                                |
         [ R5: 22k ]                         [ D ] (Pins 5-8)
              |                                |
              |                                +-------+------> +12V_SCREEN (>= 1.5mm pour)
            [ D ]                                      |             |
  GPIO 18 --[ R6: 1k ]--[ G ] Q2: BSS138-7-F       [ D3: 1N5819 ]    +--> J4 Pin 1 (+12V_SCREEN)
      |                 [ S ] (SOT-23-3)             (cathode up)         J4 Pin 2 (GND)
  [ R7: 100k ]            |                            |
      |                   |                            |
     GND                 GND                          GND
```

- **Electrical analysis & component ratings**:
  - **`Q1` (`SI4435DDY-T1-GE3`, SO-8)**: `-30 V` $V_{DSS}$, `±20 V` $V_{GS(\max)}$, `11.4 A` ($T_C$) / `9.1 A` ($T_A$), $R_{DS(\text{on})} \le 24\text{ m}\Omega$ @ $V_{GS} = -10\text{ V}$. At `3 A` continuous load, conduction loss is $P = 3^2 \times 0.024 = 0.216\text{ W}$ (yielding `< 20 °C` rise on an SO-8 package with `>= 1.5 mm` copper pour—no heatsink required). SO-8 (`1.27 mm` pitch) is also straightforward to hand-solder.
  - **Gate voltage divider (`R4 = 100 kΩ`, `R5 = 22 kΩ`, 0805 1%)**: When `Q2` is ON, $V_{GS} = -12\text{ V} \times \frac{100}{100 + 22} \approx -9.84\text{ V}$, fully enhancing `Q1` while preserving wide `V_GS` safety margin even during a `16 V` supply surge ($-13.1\text{ V}$ vs `±20 V` max).
  - **Soft-start (`C12 = 100 nF`, 50V X7R, 0805 across `Q1` S–G)**: Effective turn-on resistance $R_{\text{eff}} = R_4 \parallel R_5 \approx 18.0\text{ k}\Omega$ gives $\tau_{\text{on}} = R_{\text{eff}} C_{12} \approx 1.8\text{ ms}$, producing a smooth `~2–5 ms` output ramp. For a typical `470 µF` display input capacitance, peak inrush is limited to `~2.5–3 A` (`~34 mJ` switch dissipation, well inside `Q1`'s single-pulse SOA), preventing supply sag on `+12V_RAW` and protecting the MCU (which is additionally isolated by `D2` + `C6 = 470 µF` on `+5V_LOGIC`). Turn-off discharges via `R4` ($\tau_{\text{off}} = 10\text{ ms}$).
  - **`Q2` (`BSS138-7-F`, SOT-23-3)**: `50 V`, `200 mA`, low threshold $V_{GS(\text{th})} \le 1.5\text{ V}$, reliably driven to full saturation by `3.3 V` ESP32-C6 logic while sinking only `~0.1 mA` (`12 V / 122 kΩ`).
  - **Boot-off fail-safe (`R6 = 1 kΩ`, `R7 = 100 kΩ`, 0805 1%)**: While `ESP32-C6` is held in reset or booting (`GPIO 18` high-impedance), `R7` pulls `Q2`'s gate to `GND`, `R4` holds `Q1` `V_GS = 0 V`, and `+12V_SCREEN` stays deterministically OFF until firmware drives `GPIO 18` `HIGH`.
  - **Inductive turn-off catch diode (`D3`: `1N5819-E3/54`, DO-41 TH)**: Reuses the exact `40 V / 1 A` Schottky MPN already on the project BOM (`hardware/BOM.csv`), clamping negative inductive undershoot when cutting power to a long display cable harness.
- **RefDes numbering**: Uses `J4`, `Q1`, `Q2`, `R4`–`R7`, `C12`, `D3` so no carrier RefDes collides with existing carrier (`U1`, `U2`, `J1`–`J3`, `JP1`, `C5`–`C9`) or breakout (`U3`, `L1`, `C1`–`C4`, `C10`–`C11`, `R1`–`R3`, `D1`–`D2`) designations in the shared `hardware/BOM.csv`.
- **Alternatives considered**:
  - *Low-side N-MOSFET switch*: Rejected because disconnecting the screen's `GND` leaves the display floating at `+12 V` relative to bike/chassis/USB ground, risking ground loops or damage when USB debugging/charging.
  - *Small SOT-23 P-MOSFET (e.g., AO3401A)*: Rejected because `AO3401A` has $V_{GS(\max)} = \pm 12\text{ V}$ (zero safety margin on a `12 V` rail) and marginal thermal dissipation at `2–3 A`.
  - *Mechanical 5V relay*: Rejected due to coil current draw from `+5V`, audible clicking, contact wear, and larger PCB footprint.
  - *Integrated smart high-side load switch IC*: Viable alternative, but higher cost/part-specific footprint; discrete SO-8 P-MOSFET + SOT-23 `BSS138` uses commodity parts with drop-in multi-vendor equivalents (`SI4435DDY-T1-GE3` / `FDS6679AZ`).

### 3. ESP32-C6 GPIO Assignment (`GPIO 18`) & Carrier Layout Placement
- **Decision**: Assign `constexpr int SCREEN_PWR_PIN = 18;` in `include/pins.h` and map `U1` (`ESP32-C6-DevKitC-1`) header `J3` Pin 10 (`pad "MP14"` at `x = +11.43, y = +3.81` in `ESP32-C6-DevKitC-1.kicad_mod`, reassigned to pin `13` / `GPIO18_SCRN`) to the `SCREEN_PWR` net.
- **Rationale**: `GPIO 18` is a general-purpose non-strapping GPIO free of USB (`12/13`), UART0 (`16/17`), RGB LED (`8`), boot strapping (`9/15`), and `FrameLed` (`10`) conflicts. Physically, it sits on the right-hand side of `U1` directly adjacent to the carrier's power zone (`J1` Pin 8 `+12V_RAW`, `J3` Pin 1), allowing `Q1`, `Q2`, `R4`–`R7`, `C12`, `D3`, and `J4` to be placed on the power side of the carrier (extending the carrier outline slightly on the right/bottom if needed to preserve clearance) while keeping all high-current `12 V` switching traces (`>= 1.5 mm` wide on `1 oz` copper) away from `POT_WIPER` (`GPIO 2`), `ENC_A`/`ENC_B` (`GPIO 6`/`5`), and `CADENCE` (`GPIO 4`).
- **Alternatives considered**: `GPIO 11` (left header, next to `POT_PIN` `GPIO 2` — rejected to keep the switched `12 V` control trace away from the analog potentiometer input); `GPIO 22`/`GPIO 23` (upper-right header, farther from `+12V_RAW` at bottom-right).

### 4. Standalone `ScreenPower` Firmware Controller (`include/screen_power.h`, `src/screen_power.cpp`)
- **Decision**: Create a dedicated pure-C++ `ScreenPower` class modeled on `FrameLed` and `Motor`:
  - **Configuration (`ScreenPowerConfig`)**:
    - `int pin = -1` (safe no-op when `< 0`)
    - `bool activeHigh = true` (`HIGH` turns `Q2` and `Q1` ON, powering `+12V_SCREEN`)
    - `uint32_t standbyTimeoutMs = 600000` (10 minutes default; `0` disables automatic standby shutoff)
  - **Inputs (`ScreenPowerInputs`)**:
    - `bool activityDetected = false` (continuous activity such as `cadenceSnap.rpm > 0` or `bikeBle.isStreamingEnabled()`)
    - `bool otaActive = false` (keeps screen powered and resets inactivity while Wi-Fi OTA is active)
  - **API**:
    - `void begin(uint32_t nowMs = 0)`: resets `_lastActivityMs = nowMs`, marks state awake (`poweredOn = true`), configures `OUTPUT` via `_pinModeFn`, and writes the ON level unconditionally via `_digitalWriter`.
    - `void notifyActivity(uint32_t nowMs)`: updates `_lastActivityMs = nowMs`; if currently in standby, immediately wakes (`poweredOn = true`) and writes the ON level (deduplicated against `_lastWrittenLevel`).
    - `void update(uint32_t nowMs, const ScreenPowerInputs& inputs)`:
      - If `inputs.activityDetected || inputs.otaActive`, refresh `_lastActivityMs = nowMs` and ensure awake (`poweredOn = true`).
      - Else if `_config.standbyTimeoutMs > 0 && (nowMs - _lastActivityMs) >= _config.standbyTimeoutMs`, enter standby (`poweredOn = false`).
      - Write physical level only when changed from `_lastWrittenLevel`.
    - `void setHardwareWriters(DigitalWriteFn digitalWriter, PinModeFn pinModeFn = nullptr)`: injects test doubles on `[env:native]`.
    - Accessors: `isPoweredOn()`, `isStandby()`, `hasPin()`, `getPin()`, `getLastWrittenLevel()`, `getConfig()`.
- **Rationale**: Decoupling `ScreenPower` from `FrameLed` preserves `FrameLed`'s `60 s` visual dim-breathing standby while giving the screen a separate `10 min` power-cut timeout, clean unit tests (`test/test_screen_power/`), and zero coupling to PWM/LEDC or Echelon `0x71` RGB overrides.
- **Alternatives considered**:
  - Embedding screen power inside `FrameLed`: rejected because `FrameLed` already manages 9 PWM display modes and a `60 s` standby timeout; mixing hard `12 V` rail switching with LED pattern priority would conflate unrelated concerns.
  - Extracting a separate `ActivityTracker` class now: unnecessary indirection for two consumers in `src/main.cpp`; a lightweight `notifyBikeActivity(uint32_t nowMs)` helper in `src/main.cpp` keeps both controllers identically synchronized with minimal boilerplate.

### 5. `src/main.cpp` Integration
- **Decision**:
  - Instantiate `ScreenPower screenPower(makeScreenPowerConfig());` using `SCREEN_PWR_PIN` (`GPIO 18`) and call `screenPower.begin(millis())` in `setup()`.
  - Add a small helper `notifyActivity(uint32_t nowMs)` in `src/main.cpp` that notifies both `frameLed.notifyActivity(nowMs)` and `screenPower.notifyActivity(nowMs)` on:
    - Rotary encoder changes
    - Echelon BLE target resistance commands (`bikeBle.onTargetResistanceChanged`)
    - Fitness BLE target resistance commands (`fitnessBle.onTargetResistanceChanged`)
    - Echelon `0x71` LED commands (`bikeBle.onLedCommand`)
    - Serial manual overrides (`'f'`, `'r'`, `'s'`)
    - BLE client connect/disconnect count transitions (alongside `frameLed.triggerBlePairing(nowMs)`)
  - Update `screenPower` in a helper `updateStatusOutputs(uint32_t nowMs, bool activityDetected)` (or alongside `updateFrameLed`) on every `loop()` tick, including inside the `if (wifiOta.isActive())` early-return branch (`otaActive = true`) so the screen never cuts out mid-OTA.
- **Rationale**: Guarantees both `FrameLed` and `ScreenPower` observe the exact same wake and activity events with zero extra latency before the hard potentiometer safety cutoff at the top of `loop()`.

## Risks / Trade-offs

- **[Risk] Reversed `12 V` input polarity at `J1` Pin 8 bypasses `Q1` via its intrinsic body diode** -> Mitigation: Reverse-polarity diode `D1` is on the standalone `ap63300_5v_breakout`, not upstream of `+12V_RAW` on the carrier. Because `J1` and `J4` are polarized connectors and adding a `3 A` series diode in the screen path would add `~1.2 W` heat and voltage drop, document explicit polarity verification before first power-up in `docs/hardware_design.md` and `tasks.md` (and clearly mark `+12V` / `GND` silkscreen at `J4`).
- **[Risk] High capacitive inrush from a tablet power input could stress `Q1` or momentarily dip `+12V_RAW`** -> Mitigation: `C12 = 100 nF` across `Q1` S–G with `R4 || R5 = 18 kΩ` limits turn-on slew (`~2–5 ms`), `SI4435DDY-T1-GE3` has high pulsed current and SOA margin (`11.4 A` continuous), and `ESP32-C6` is shielded from `+12V_RAW` dips by `D2` + `C6` (`470 µF`).
- **[Risk] Hard power cut to an Android tablet after standby forces a cold boot on next wake** -> Mitigation: Default `10 min` (`600000 ms`) timeout prevents accidental shutoffs during mid-ride pauses, and `standbyTimeoutMs` is trivially configurable (including `0` to keep the screen continuously powered).
- **[Risk] Physical header pin coordinate mismatch on `ESP32-C6-DevKitC-1.kicad_mod` for `GPIO 18`** -> Mitigation: Cross-check `pad "MP14"` (`x = +11.43, y = +3.81`, J3 Pin 10) against Espressif's `ESP32-C6-DevKitC-1 v1.2` schematic and verify KiCad ERC/DRC cleanly before fabrication.
- **[Risk] Carrier PCB space near `J1` / `J3` / `C5` may be tight for `J4` and the MOSFET stage** -> Mitigation: Confirm clearances during KiCad layout and modestly expand the right or bottom board edge if needed to maintain `>= 1.5 mm` power pours and solid `B.Cu` ground continuity.
