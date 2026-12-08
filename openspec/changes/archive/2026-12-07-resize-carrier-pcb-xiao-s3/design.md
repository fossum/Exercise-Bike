# Design

## Mechanical Layout (`70.0 mm × 55.0 mm`)

- **Outline**: `(100.0, 70.0)` to `(170.0, 125.0)` (`70.0 mm × 55.0 mm`).
- **Mounting Holes (`H1`–`H4`)**: `2.5 mm` NPTH (`MountingHole_2.5mm.kicad_mod`, `5.5 mm` courtyard) at `(104.0, 73.5)`, `(166.0, 73.5)`, `(104.0, 121.5)`, `(166.0, 121.5)` — `62.0 mm × 48.0 mm` center-to-center.
- **Placement Zones**:
  - Top-center (`U1`): `Seeed_XIAO_ESP32S3` (`21.0 × 17.8 mm`) with USB-C facing the top edge (`y = 70.0`).
  - Left edge (`J5`, `R8`, `J2`): Frame LED header `J5` + `100 Ω` resistor `R8` and 3-pin encoder header `J2`, inset clear of `H1`/`H3`.
  - Bottom-left/center (`C6`, `C8`, `J3`, `JP1`, `C5`, `C7`): `4-pin` regulator socket `J3` + `JP1` bridge and bulk/HF decoupling caps.
  - Right (`U2`, `J1`): `TB6612FNG` module and 9-pin bike harness `J1` between `H2` and `H4`.
  - Bottom-right (`Q1`, `Q2`, `R4`–`R7`, `C12`, `D3`, `J4`): Switched 12V screen power stage with `1.5 mm` copper on `+12V_RAW → Q1 → +12V_SCREEN → J4`, isolated from `POT_WIPER`/`ENC_A`/`ENC_B`/`CADENCE`.

## MCU Selection: Seeed Studio XIAO ESP32S3

- OTA-enabled firmware (`BLE + WiFi + ArduinoOTA`) is `~1.18 MB` on ESP32-S3 (`35.4%` of `3.19 MB` slot under `default_8MB.csv`, leaving `~2.15 MB` free per slot) vs. `74.1%` on a 4 MB ESP32-C6 (`min_spiffs.csv`).
- Physical `14-pin` XIAO footprint (`21.0 × 17.8 mm`, `15.24 mm` row spacing) is 100% pin-compatible with XIAO ESP32C6.
- `D7` (`GPIO 44`, UART0 RX) is high-Z at reset so `R7` (`100 kΩ`) holds `Q2`/`Q1` OFF until firmware drives `SCREEN_PWR_PIN` HIGH; `D6` (`GPIO 43`, UART0 TX) is left unconnected.
