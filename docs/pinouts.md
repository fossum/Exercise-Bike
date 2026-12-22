# Device and Connector Pinouts

## Bike Connectors

Bike connectors are always described from the left side to the right side when looking at
the pin-socket with the notches facing you.

### 9-Pin Connector

| Pin | Signal | Board Pin | Description |
| --- | --- | --- | --- |
| 1 | Motor Positive | Motor A+ (on H-bridge) | The positive driver for the resistance motor. |
| 2 | Motor Negative | Motor A- (on H-bridge) | The negative driver for the resistance motor. |
| 3 | Potentiometer Ground | Ground | The ground pin for the potentiometer. |
| 4 | Potentiometer Signal | ADC Pin | The signal return from the potentiometer. |
| 5 | Potentiometer Vcc | 3.3V rail | The power source for the potentiometer. |
| 6 | Cadence Signal? | GPIO w/interrupt | Reed switch pulse input w/interrupt. |
| 7 | Cadence Ground? | Ground | The cadence sensor's ground return. |
| 8 | +12V DC | 12V rail | The supply from the bike's 12 volt power brick. |
| 9 | 12V GND | Ground | The supply return from the bike's power brick. |

### 3-Pin Encoder Connector

| Pin | Signal | Board Pin | Description |
| --- | --- | --- | --- |
| 1 | Signal A | GPIO w/interrupt | Quadrature Phase A (`CLK`) GPIO w/interrupt. |
| 2 | Signal B | GPIO w/interrupt | Quadrature Phase B (`DT`) GPIO w/interrupt. |
| 3 | Ground | Ground | The sensor's ground return. |

### 2-Pin Frame LED Connector

| Pin | Signal | Board Pin | Description |
| --- | --- | --- | --- |
| 1 | LED Cathode (`-`) | `GND` | Frame status LED negative/ground return (left pin, notches facing you). |
| 2 | LED Anode (`+`) | `GPIO 10` (`FRAME_LED_PIN`) via `100 Ω` | Frame status LED positive drive through external `100 Ω` series resistor (right pin, notches facing you). |

---

## Controller PCB Connectors (`J1`–`J5`)

Connector pinouts for the `70.0 mm × 55.0 mm` carrier PCB (`hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_sch` / `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb`), using vertical 2.54 mm (0.1 in) pitch headers that match the bike's 9-pin, 3-pin, and 2-pin JST-compatible harnesses plus the 4-pin regulator socket 1:1.

### `J1` — `Bike_9Pin` (`1x09`, `2.54 mm` Pitch)

| Pin | Symbol Pin | PCB Net | Connected To | Description |
| --- | --- | --- | --- | --- |
| 1 | `Pin_1` | `MOTOR_A_POS` | `U2` Pin 7 (`AO1`) | Motor Positive (H-bridge channel A output 1). |
| 2 | `Pin_2` | `MOTOR_A_NEG` | `U2` Pin 8 (`AO2`) | Motor Negative (H-bridge channel A output 2). |
| 3 | `Pin_3` | `GND` | Common `GND` | Potentiometer ground return. |
| 4 | `Pin_4` | `POT_WIPER` | `U1` `D2`/`GPIO 3` (`POT_PIN`), `C9` (`100 nF`) | Potentiometer ADC wiper signal. |
| 5 | `Pin_5` | `+3V3` | `U1` `3V3` rail, `U2` `VCC` | Potentiometer excitation (`+3V3`, never `+5V`). |
| 6 | `Pin_6` | `CADENCE` | `U1` `D0`/`GPIO 1` (`CADENCE_PIN`) | Cadence reed-switch pulse input. |
| 7 | `Pin_7` | `GND` | Common `GND` | Cadence sensor ground return. |
| 8 | `Pin_8` | `+12V_RAW` | `J3` Pin 1 (`VIN`), `Q1` Source, `JP2` Pin 1 | `+12V` DC power supply from bike power brick. |
| 9 | `Pin_9` | `GND` | Common `GND` | `12V` DC power supply return ground. |

### `J2` — `Encoder_3Pin` (`1x03`, `2.54 mm` Pitch)

| Pin | Symbol Pin | PCB Net | Connected To | Description |
| --- | --- | --- | --- | --- |
| 1 | `Pin_1` | `ENC_A` | `U1` `D4`/`GPIO 5` (`ENC_PIN_A`) | Quadrature Phase A (`CLK`). |
| 2 | `Pin_2` | `ENC_B` | `U1` `D5`/`GPIO 6` (`ENC_PIN_B`) | Quadrature Phase B (`DT`). |
| 3 | `Pin_3` | `GND` | Common `GND` | Encoder ground return. |

### `J3` — `Regulator_1x4` (`1x04`, `2.54 mm` Pitch)

| Pin | Symbol Pin | PCB Net | Connected To | Description |
| --- | --- | --- | --- | --- |
| 1 | `Pin_1` | `+12V_RAW` | `J1` Pin 8, `Q1` Source | `+12V` DC input to regulator module. |
| 2 | `Pin_2` | `GND` | Common `GND` | Regulator ground return. |
| 3 | `Pin_3` | `+5V_MOTOR` | `U2` `VM`, `C5`, `C7`, `JP1` Pin 1 | Main `5.0V` motor rail (Pins 1–3 fit a standard 3-pin regulator). |
| 4 | `Pin_4` | `+5V_LOGIC` | `U1` `5V`, `C6`, `C8`, `JP1` Pin 2 | Isolated `~4.6V` MCU rail (bridge `JP1` only if using a 3-pin regulator). |

### `J4` — `Screen_12V_2Pin` (`1x02`, `2.54 mm` Pitch, JST-Compatible)

| Pin | Symbol Pin | PCB Net | Connected To | Description |
| --- | --- | --- | --- | --- |
| 1 | `Pin_1` | `+12V_SCREEN` | `Q1` Drain (Pins 5–8), `JP2` Pin 2, `D3` Cathode | Switched `+12V` display power output (up to `3 A` continuous; soft-started via `Q1`/`C12`; OFF in standby/reset). Bridge `JP2` for unswitched always-on `+12V_RAW`. |
| 2 | `Pin_2` | `GND` | Common `GND` | Display ground return (solidly tied to carrier ground plane). |

### `J5` — `Frame_LED_2Pin` (`1x02`, `2.54 mm` Pitch)

| Pin | Symbol Pin | PCB Net | Connected To | Description |
| --- | --- | --- | --- | --- |
| 1 | `Pin_1` | `GND` | Common `GND` | Frame status LED cathode (`-`). |
| 2 | `Pin_2` | `FRAME_LED_ANODE` | `R8` (`100 Ω`) → `U1` `D1`/`GPIO 2` (`FRAME_LED_PIN`) | Frame status LED anode (`+`) via `100 Ω` series resistor `R8`. |

---

## Target Board

- **Carrier PCB Target (Default):** `seeed_xiao_esp32s3` (Seeed Studio XIAO ESP32S3, 8 MB flash + 8 MB PSRAM, `default_8MB.csv` dual-OTA partitions)
- **Pin-Compatible Drop-In:** `seeed_xiao_esp32c6` (Seeed Studio XIAO ESP32C6, 4 MB flash with `min_spiffs.csv`, identical physical XIAO pin positions)
- **Breadboard Fallback:** `esp32-c6-devkitc-1` (ESP32-C6-DevKitC-1, 8 MB flash with `default_8MB.csv`)

> **Pin Reservation Note:** On XIAO ESP32S3, `D6`/`GPIO 43` (UART0 TX) drives the passive piezo buzzer (`BZ1` via `R9` `100 Ω`; may emit a faint click on cold boot); `D7`/`GPIO 44` (UART0 RX) is high-Z at reset so `R7` (`100 kΩ`) holds `Q2`/`Q1` safely OFF; `GPIO 19`/`20` (native USB) and `GPIO 21` (onboard LED) are internal to the module.

For the 12V-to-5V buck regulator, split-rail isolation (`+5V_MOTOR` vs. `+5V_LOGIC`), switched 12V screen power stage, KiCad schematics/PCBs, and BOM, see [`docs/hardware_design.md`](hardware_design.md).

---

## GPIO Assignment Summary (`Seeed Studio XIAO ESP32S3`)

| XIAO Pin | GPIO | Code Constant | Device / Subsystem | Signal / Function | Mode | Notes |
| --- | --- | --- | --- | --- | --- | --- |
| `D0` | `GPIO 1` | `CADENCE_PIN` | Cadence Sensor | Reed Switch Pulse | `INPUT_PULLUP` | Hardware interrupt (`FALLING`) to GND; 240 ms debounce, 3000 ms stop timeout, 250 RPM ceiling |
| `D1` | `GPIO 2` | `FRAME_LED_PIN` | Frame Status LED (`J5`) | Single-Color PWM | `OUTPUT` (8-bit PWM) | Drives `J5` Pin 2 via carrier `R8` (`100 Ω`); see [`docs/frame-led.md`](frame-led.md) |
| `D2` (`A2`) | `GPIO 3` | `POT_PIN` | Resistance Potentiometer | Wiper (ADC1) | `INPUT` (12-bit ADC) | 3.3V max (power pot from 3V3, not 5V); safe range 400–1920 raw ADC |
| `D3` | `GPIO 4` | `PIN_PWM` | Resistance Motor Driver | `PWMA` | `OUTPUT` | 8-bit PWM speed control (`35%`–`80%` ramped in auto mode; `80%` manual) |
| `D4` | `GPIO 5` | `ENC_PIN_A` | Rotary Encoder | Phase A (`CLK`) | `INPUT_PULLUP` | Hardware interrupt (`CHANGE`) |
| `D5` | `GPIO 6` | `ENC_PIN_B` | Rotary Encoder | Phase B (`DT`) | `INPUT_PULLUP` | Hardware interrupt (`CHANGE`) |
| `D6` | `GPIO 43` | `BUZZER_PIN` | Wake Piezo Buzzer (`BZ1`) | Passive Piezo (`tone()`) | `OUTPUT` | Drives `BZ1` via `R9` (`100 Ω`) for boot/wake chimes; faint click on cold power-on |
| `D7` | `GPIO 44` | `SCREEN_PWR_PIN` | Switched 12V Screen Output (`J4`) | High-Side Switch Enable | `OUTPUT` | Active `HIGH` enables `Q2`/`Q1` (`+12V_SCREEN` on `J4` Pin 1); `R7` (`100 kΩ`) pull-down keeps OFF on reset; no effect when `JP2` is bridged (can be set to `-1` in `platformio_override.ini`); see [`docs/hardware_design.md`](hardware_design.md) |
| `D8` | `GPIO 7` | `PIN_AIN2` | Resistance Motor Driver | `AIN2` | `OUTPUT` | Active `HIGH` for Reverse (decreases Pot ADC) |
| `D9` | `GPIO 8` | `PIN_AIN1` | Resistance Motor Driver | `AIN1` | `OUTPUT` | Active `HIGH` for Forward (increases Pot ADC) |
| `D10` | `GPIO 9` | `PIN_STBY` | Resistance Motor Driver | `STBY` | `OUTPUT` | Drive `HIGH` (3.3V) to enable H-bridge; `LOW` (0V) to standby when idle |

---

## Overriding Pins via `platformio_override.ini`

Any pin constant in [`include/pins.h`](../include/pins.h) can be overridden at compile time without editing tracked source files by adding `-D<PIN_NAME>=<value>` to `build_flags` in your local (gitignored) `platformio_override.ini` (see [`platformio_override.ini.example`](../platformio_override.ini.example)) or via `PLATFORMIO_BUILD_FLAGS`:

```ini
[platformio]
default_envs = esp32-c6-devkitc-1

[env:esp32-c6-devkitc-1]
build_flags =
    ; Disable unwired optional peripherals on a dev board:
    -DFRAME_LED_PIN=-1
    -DSCREEN_PWR_PIN=-1
    -DBUZZER_PIN=-1
    ; Or remap any GPIO for custom breadboard wiring:
    ; -DPOT_PIN=2
```

- **Optional pins (`>= -1`):** `FRAME_LED_PIN`, `SCREEN_PWR_PIN`, `BUZZER_PIN`, `ENC_PIN_SW`, `PIN_PWM`, and `PIN_STBY` accept `-1` to disable the feature/pin.
- **Required pins (`>= 0`):** `POT_PIN`, `PIN_AIN1`, `PIN_AIN2`, `ENC_PIN_A`, `ENC_PIN_B`, and `CADENCE_PIN` must be non-negative GPIO numbers (invalid values fail at compile time via `static_assert`).
- **OTA inheritance:** `build_flags` placed under a base environment (such as `[env:esp32-c6-devkitc-1]` or `[env:seeed_xiao_esp32s3]`) are automatically inherited by its `-ota` environment.

---

## Device Details

### 1. Resistance Potentiometer (`Potentiometer`)

| Signal | ESP32-C6 Pin | Configuration |
| --- | --- | --- |
| Wiper (Analog Output) | `GPIO 2` (`POT_PIN`) | `INPUT`, 12-bit ADC (`0`–`4095`), 16-sample average, `0 ms` sample delay |

---

### 2. Resistance Motor Driver (`Motor`)

| Signal | ESP32-C6 Pin | Configuration |
| --- | --- | --- |
| `AIN1` | `GPIO 20` (`PIN_AIN1`) | `OUTPUT` |
| `AIN2` | `GPIO 19` (`PIN_AIN2`) | `OUTPUT` |
| `STBY` *(optional)* | `GPIO 7` (`PIN_STBY`) | `OUTPUT` (`HIGH` when running, `LOW` when stopped/idle) |
| `PWM` *(optional)* | `GPIO 21` (`PIN_PWM`) | `OUTPUT` (8-bit resolution, `35%`–`80%` ramped auto / `80%` manual) |

**Direction Logic:**

`PIN_AIN1` and `PIN_AIN2` are assigned so that `Forward` increases the potentiometer ADC reading and `Reverse` decreases it:

| Mode | Serial Command | `PIN_AIN1` (`GPIO 20`) | `PIN_AIN2` (`GPIO 19`) | `PIN_PWM` (`GPIO 21`) | `PIN_STBY` (`GPIO 7`) | Effect |
| --- | --- | --- | --- | --- | --- | --- |
| `Forward` | `'f'` | `HIGH` | `LOW` | `35%`–`80%` auto / `80%` (`204`) manual | `HIGH` | Increases Pot ADC (higher resistance) |
| `Reverse` | `'r'` | `LOW` | `HIGH` | `35%`–`80%` auto / `80%` (`204`) manual | `HIGH` | Decreases Pot ADC (lower resistance) |
| `Stopped` | `'s'` | `LOW` | `LOW` | `0%` (`0`) | `LOW` | Motor stopped (H-bridge in standby) |

---

### 3. Rotary Encoder (`RotaryEncoder`)

| Signal | ESP32-C6 Pin | Configuration |
| --- | --- | --- |
| Phase A (`CLK`) | `GPIO 6` (`ENC_PIN_A`) | `INPUT_PULLUP`, `CHANGE` interrupt |
| Phase B (`DT`) | `GPIO 5` (`ENC_PIN_B`) | `INPUT_PULLUP`, `CHANGE` interrupt |
| Push Button (`SW`) | Not wired (`-1`, `ENC_PIN_SW`) | Optional `INPUT_PULLUP` (active-low, 200 ms debounce) |

---

### 4. Cadence Sensor (`CadenceSensor`)

| Signal | ESP32-C6 Pin | Configuration |
| --- | --- | --- |
| Reed Switch Pulse | `GPIO 4` (`CADENCE_PIN`) | `INPUT_PULLUP`, `FALLING` interrupt (`240 ms` debounce, `3000 ms` stop timeout, `250 RPM` ceiling) |

---

### 5. Echelon BLE Peripheral (`EchelonBLE`)

| Interface | Radio / Stack | Configuration |
| --- | --- | --- |
| BLE GATT Peripheral | ESP32-C6 2.4 GHz BLE (NimBLE) | Advertises `0bf669f0-45f2-11e7-9598-0800200c9a66` as `ECHEX-5s-109843`; primary service `0x69f1` (`0x69f2` Write, `0x69f3` Read/Notify, `0x69f4` Notify) |

---

### 6. Frame Status LED (`FrameLed`)

| Signal | ESP32-C6 Pin | Configuration |
| --- | --- | --- |
| Single-Color Status LED | `GPIO 10` (`FRAME_LED_PIN`, or `-1` when unwired) | `OUTPUT`, 8-bit PWM (`activeHigh = true`, default `maxBrightness = 200`). Requires an external current-limiting resistor or low-side transistor driver — see [`docs/frame-led.md`](frame-led.md) for schematics, electrical specs, and status patterns. |

---

### 7. Switched 12V Screen Power (`ScreenPower`)

| Signal | ESP32-C6 Pin | Configuration |
| --- | --- | --- |
| Switched `12 V` Screen Enable | `GPIO 18` (`SCREEN_PWR_PIN`, or `-1` when unwired) | `OUTPUT`, active-high (`HIGH` = `+12V_SCREEN` ON at `J4` Pin 1, `LOW` = standby OFF). Default standby timeout `600000 ms` (10 min, independent of `FrameLed`'s `60 s` timeout); driven through high-side soft-start P-MOSFET `Q1` + low-side N-MOSFET `Q2` with `100 kΩ` boot-off pull-down — see [`docs/hardware_design.md`](hardware_design.md). |
