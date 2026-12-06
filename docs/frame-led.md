# Exercise Bike Frame Status LED — Hardware Specifications & Patterns

Hardware interface specifications, external drive circuits, bench verification steps, and visual status patterns for the exercise bike frame's single-color PWM status LED (`FrameLed`).

> Overall ESP32-C6 pin assignments are summarized in [`docs/pinouts.md`](pinouts.md). Wi-Fi OTA setup and triggers are documented in [`docs/wifi-ota.md`](wifi-ota.md).

---

## Measured Electrical Characteristics

Bench observations on the bike frame's built-in status LED:

| Parameter | Observed / Target Value | Notes |
| --- | --- | --- |
| LED Type | Single-color LED | Driven with single-channel PWM (`analogWrite` / ESP32-C6 LEDC) |
| Dim Turn-On Voltage ($V_{f,\text{min}}$) | `~2.4 V` | Very dim illumination begins near `2.4 V` |
| Bright Operating Voltage ($V_f$) | `~2.7 V` | Bright illumination near `2.7 V` (consistent with blue/white/green LED junction) |
| Maximum Rated Forward Current ($I_{f,\max}$) | *Unverified — measure on bench* | Treat conservatively (`<= 10–15 mA`) until verified with a multimeter |
| Internal Series Resistor | *Unverified* | Assume **no** internal current-limiting resistor is present |
| ESP32-C6 GPIO Output High ($V_{OH}$) | `~3.3 V` | Rated max source/sink current is `20–40 mA` absolute max; target `<= 10–12 mA` continuous |
| Default ESP32-C6 Pin | `GPIO 10` (`FRAME_LED_PIN`) | Non-strapping LEDC-capable GPIO in [`include/pins.h`](../include/pins.h); set `-1` when unwired |

> [!CAUTION]
> **Do not connect the frame LED directly to a `3.3 V` ESP32-C6 GPIO pin without an external series resistor.** Because the LED is already bright at `~2.7 V`, the steep diode I–V curve between `2.7 V` and `3.3 V` can draw excessive instantaneous current, damaging the LED or the ESP32-C6 output driver. Software PWM (`maxBrightness`) limits **average** current only; an external resistor is still mandatory to cap **peak** instantaneous current during every PWM ON pulse.

---

## Recommended External Drive Circuits

### Option A: Direct 3.3 V GPIO + Series Current-Limiting Resistor (Recommended Starting Point)

Use this minimal circuit when bench measurement confirms the frame LED achieves comfortable brightness at `<= 15 mA` (typical for a single indicator LED).

```text
ESP32-C6-DevKitC-1                          Bike Frame LED
+------------------+        R1              +------------+
|          GPIO 10 |-----[ 150 ohm ]------->| (+) Anode  |
|                  |     (100-220 ohm)      |            |
|              GND |------------------------| (-) Cathode|
+------------------+                        +------------+
```

**Firmware configuration:** `FRAME_LED_PIN = 10`, `activeHigh = true`, `maxBrightness = 200` (default).

**Peak Current Estimates ($I_{\text{peak}} = \frac{V_{OH} - V_f}{R_1}$, assuming $V_{OH} = 3.3\text{ V}$):**

| Series Resistor ($R_1$) | Peak Current at $V_f = 2.7\text{ V}$ | Worst-Case Current at $V_f = 2.4\text{ V}$ | Resistor Power ($P = I^2 R$) | Recommendation |
| --- | --- | --- | --- | --- |
| `220 Ω` | `~2.7 mA` | `~4.1 mA` | `< 4 mW` | Ultra-conservative first smoke test |
| `150 Ω` | `~4.0 mA` | `~6.0 mA` | `< 6 mW` | **Recommended starting value** (1/4 W resistor) |
| `100 Ω` | `~6.0 mA` | `~9.0 mA` | `< 9 mW` | Brighter, still well within GPIO & indicator LED limits |
| `68 Ω` | `~8.8 mA` | `~13.2 mA` | `< 12 mW` | Only after verifying $I_f$ and brightness on the bench |

### Option B: Low-Side NPN or Logic-Level N-MOSFET Driver (Higher Current or 5 V / 12 V Rail)

Use a low-side switching transistor if bench testing shows the bike's frame LED assembly is a multi-LED array requiring `> 15 mA`, or if you prefer powering it from the `5 V` / `12 V` rail instead of the ESP32-C6 `3.3 V` GPIO driver.

```text
                                            V_SUP (3.3V, 5V, or 12V)
                                                      |
                                                [ R_led ]  (sized for V_SUP, V_f, I_target)
                                                      |
                                                 (+)  v  Frame LED
                                                 (-)  |
ESP32-C6-DevKitC-1                                    |
+------------------+        R_b/R_g              C / D+
|          GPIO 10 |-----[ 1 k ohm ]------> B/G  |  Q1 (2N2222 NPN or 2N7000/AO3400 N-MOSFET)
|                  |                             E / S+
|                  |             +--[ 10 k ]--+       |
|              GND |-------------+------------+-------+
+------------------+     (pull-down keeps LED off during boot/reset)
```

- **Firmware configuration:** `FRAME_LED_PIN = 10`, `activeHigh = true` (GPIO `HIGH` turns Q1 ON and lights the LED). If using an inverting high-side PNP/P-MOSFET driver, set `activeHigh = false` in `FrameLedConfig`.
- **Sizing `R_led`:** $R_{\text{led}} = \frac{V_{\text{SUP}} - V_f - V_{CE(\text{sat})}}{I_{\text{target}}}$ (e.g., for $V_{\text{SUP}} = 5\text{ V}$, $V_f = 2.7\text{ V}$, $V_{CE(\text{sat})} \approx 0.2\text{ V}$, and $I_{\text{target}} = 15\text{ mA}$: $R_{\text{led}} \approx 140\text{ }\Omega \rightarrow 150\text{ }\Omega$, 1/4 W).
- **Pull-down resistor (`10 kΩ`):** Keeps the transistor gate/base firmly `LOW` while the ESP32-C6 is resetting before `setup()` initializes `GPIO 10`.

---

## Bike Harness & Bench Measurements Log

Record your measured bike-specific LED harness details here once probed:

| Field | Value |
| --- | --- |
| Bike Connector / Pinout *(notches facing you, left-to-right)* | 2-pin white connector: **Pin 1 (left)** = Cathode (`-` / `GND`), **Pin 2 (right)** = Anode (`+` / `GPIO 10` via `100 Ω`) |
| Measured $V_f$ at Operating Current | `~2.57 V` (measured `3.34 mA` with `220 Ω` at `3.3 V`) |
| Measured Operating Current ($I_f$) | `3.34 mA` with `220 Ω` at `3.3 V` (`~6–7 mA` with `100 Ω` at `3.3 V`) |
| Selected Circuit & Resistor Value | **Option A** — Direct `GPIO 10` + **`100 Ω` (1/4 W)** series resistor |

---

## Bench Bring-Up & Safety Checklist

Before connecting the LED permanently inside the bike housing:

1. **Start conservative:** Wire **Option A** with a `150 Ω` (or `220 Ω`) series resistor and insert a multimeter (in `mA` DC mode) in series with the LED.
2. **Verify polarity & initial state:** Boot the ESP32-C6 and confirm the LED initializes off and begins the slow BLE Advertising blink (`500 ms` on / `1500 ms` off).
3. **Measure steady peak current:** Connect a BLE client so the LED holds steady `BleConnected` brightness (or temporarily test with `maxBrightness = 255`) and read the multimeter current:
   - Confirm current is `<= 12 mA` for direct GPIO drive (Option A).
   - If the LED is too dim at `150 Ω` and current is `< 5 mA`, step down to `100 Ω` and re-measure.
   - If comfortable brightness requires `> 15 mA`, switch to **Option B** (transistor driver).
4. **Tune software ceiling:** Adjust `FrameLedConfig::maxBrightness` (default `200` / `255`) and `standbyPeakBrightness` (default `32` / `255`, or `0` to turn completely off in stand-by) to taste.

---

## Visual Status Patterns & Priority Reference

`FrameLed` resolves the active display mode in strict descending priority (1 = highest):

| Priority | Mode | Trigger / Condition | Single-Color Pattern |
| --- | --- | --- | --- |
| 1 | `OtaError` | Latched for `5000 ms` when Wi-Fi OTA exits with an error | Triple-pulse alert burst every `1000 ms` (`80 ms` pulses at `0`, `160`, `320 ms`) |
| 2 | `OtaUpdating` | Wi-Fi OTA flash upload active (refreshed via progress hook) | Rapid `4 Hz` blink (`125 ms` on / `125 ms` off) |
| 3 | `OtaReady` | Wi-Fi connected and `espota` listener waiting for upload | Double-blink heartbeat every `1500 ms` (`120 ms` pulses at `0`, `240 ms`) |
| 4 | `OtaConnecting` | Wi-Fi STA connecting after BLE OTA start command | Medium `2 Hz` blink (`250 ms` on / `250 ms` off) |
| 5 | `BlePairing` | Latched for `1200 ms` on any BLE client connect or disconnect | Quick `5 Hz` confirmation burst (`100 ms` on / `100 ms` off) |
| 6 | `EchelonOverride` | Valid Echelon BLE `0x71` command received while Echelon client is connected | Off (`0%`) if all payload bytes are `0x00`; solid active brightness for 1–2 B non-zero payloads; proportional `max(R, G, B)` brightness for `>= 3 B` payloads. Cleared on disconnect. |
| 7 | `BleConnected` | Awake and at least one BLE client connected | Steady solid active brightness |
| 8 | `BleAdvertising` | Awake and no BLE clients connected | Slow single blink (`500 ms` on / `1500 ms` off) |
| 9 | `Standby` | Inactive for `60 s` (zero cadence, no encoder/BLE/OTA activity, no active Echelon `0x71` override) | Dim slow breathing (`4000 ms` cycle, `0` to `standbyPeakBrightness`; `0` = off) |

**Wake triggers from `Standby`:** Any crank cadence (`rpm > 0`), rotary encoder movement, BLE connect/disconnect transition (which also fires the `BlePairing` quick-blink burst), BLE resistance command, Echelon `0x71` command, serial manual override, or Wi-Fi OTA activation.
