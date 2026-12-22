# Exercise Bike Firmware (ESP32-C6)

Custom PlatformIO / Arduino firmware for the `esp32-c6-devkitc-1` that drives a motorized exercise bike resistance actuator, reads potentiometer position, rotary encoder input, and reed-switch cadence, switches the `12 V` display power rail off after extended standby (`10 min` default, independent of the `60 s` frame status LED standby), and exposes Bluetooth Low Energy (BLE) fitness services (Echelon BLE, FTMS, CPS, and CSC) plus on-demand BLE-triggered Wi-Fi OTA updates.

See [`docs/pinouts.md`](docs/pinouts.md) for wiring and GPIO assignments, [`docs/hardware_design.md`](docs/hardware_design.md) for the standalone 4-pin 5V buck breakout (`VIN, GND, VOUT, VOUT_MCU` with 3-pin regulator fallback bridge), the high-side soft-start switched `12 V` screen output (`J4`), KiCad schematics/PCBs, and BOM, [`docs/manufacturing-tests.md`](docs/manufacturing-tests.md) for manufacturing and assembly tests, [`docs/frame-led.md`](docs/frame-led.md) for frame status LED hardware specs and blink patterns, [`docs/wifi-ota.md`](docs/wifi-ota.md) for Wi-Fi OTA setup and usage, and [`platformio.ini`](platformio.ini) for build and test environments.

## Wi-Fi OTA Firmware Updates (Quick Start)

Wi-Fi stays off during normal workouts and is activated on demand via the BLE Maintenance/OTA service (`e5c4e100-45f2-11e7-9598-0800200c9a66`), locking out motor movement while updating:

1. Copy [`platformio_override.ini.example`](platformio_override.ini.example) to `platformio_override.ini` (gitignored) and set `OTA_WIFI_SSID` / `OTA_WIFI_PASSWORD` (or pass them via `PLATFORMIO_BUILD_FLAGS`; omitting credentials builds cleanly with OTA disabled).
2. Flash once over USB serial to apply the `default_8MB.csv` dual-slot OTA partition layout: `pio run -e esp32-c6-devkitc-1 -t upload` (or `python3 scripts/upload_firmware.py --method usb --full-flash` using a compiled build).
3. Push wireless updates with [`scripts/upload_firmware.py`](scripts/upload_firmware.py) (install optional BLE support once via `pip install -r scripts/requirements-upload.txt` to auto-trigger OTA over BLE, or pass `--skip-ble` if OTA mode is already `READY`):
   - `python3 scripts/upload_firmware.py` (uploads `.pio/build/esp32-c6-devkitc-1/firmware.bin` via BLE-triggered Wi-Fi OTA)
   - `python3 scripts/upload_firmware.py path/to/firmware.bin --method usb` (flashes an arbitrary `.bin` over USB serial; add `--dry-run` to inspect commands first)

See [`docs/wifi-ota.md`](docs/wifi-ota.md) for full details on compile-time flags, GATT status values, motor safety lockdown, and boot rollback verification.

## CI & Firmware Artifacts

GitHub Actions ([`.github/workflows/ci.yml`](.github/workflows/ci.yml)) runs on every pull request targeting `main` and every push to `main`:

- Lints [`platformio.ini`](platformio.ini) and dynamically discovers all defined environments.
- Runs the native unit test suite (`pio test -e native`).
- Compiles every firmware environment and uploads per-environment build artifacts (`firmware-<env>`, containing `firmware.bin`, `bootloader.bin`, `partitions.bin`, and `firmware.elf`) retained for 30 days.
- Reports an aggregate **`CI`** status check required by `main` branch protection before any feature branch PR can be merged.

---

> [!CAUTION]
> **READ THIS DISCLAIMER CAREFULLY BEFORE BUILDING, WIRING, FLASHING, OR OPERATING THIS PROJECT.**
> Modifying exercise equipment and connecting custom electronics involves serious risks of electrical damage, mechanical failure, fire, and personal injury. By using any code, schematics, pinouts, or documentation in this repository, you assume all risks and full responsibility for your actions.

## Disclaimer, Warranty, and Limitation of Liability

### 1. Use at Your Own Risk
This project—including all source code, firmware, wiring tables, pinouts, specifications, and documentation—is an experimental, hobbyist DIY project provided strictly for educational and informational purposes. You are solely responsible for verifying all electrical connections, voltage levels, current limits, polarity, mechanical end-stops, and firmware behavior before applying power or riding any modified equipment.

### 2. Electrical, Mechanical, and Personal Safety Hazards
- **Electrical & Fire Risk:** Incorrect wiring, reverse polarity, short circuits, improper voltage regulation (such as applying 5V or 12V to 3.3V logic/ADC pins), or stalled/overdriven motors can permanently destroy microcontrollers, motor drivers, sensors, or power supplies and may create an overheating or fire hazard.
- **Mechanical & Riding Risk:** Software bugs, sensor faults, potentiometer wear, or unexpected BLE commands can cause the resistance motor to move unexpectedly, bind against physical stops, or abruptly change pedaling resistance while in use, which may cause mechanical damage or personal injury.
- **Manufacturer Warranty:** Opening, rewiring, or modifying a commercial exercise bike will likely void the manufacturer's warranty and may violate the manufacturer's terms of use.

### 3. Not Certified / Not for Medical or Safety-Critical Use
This hardware and firmware design has **not** been tested, certified, or approved by any regulatory, safety, or standards body (including UL, CE, FCC, or medical device authorities). Reported fitness metrics (including cadence, resistance level, and estimated power) are approximations and are not guaranteed to be accurate. Do not rely on this project for medical, diagnostic, therapeutic, or safety-critical applications.

### 4. No Affiliation & Trademarks
This is an independent, unofficial project and is **not** affiliated with, endorsed by, sponsored by, or associated with Echelon Fitness Multimedia, LLC or any other equipment or fitness-app manufacturer. All product names, logos, brands, and trademarks referenced in this repository are the property of their respective owners and are used solely for identification and interoperability purposes.

### 5. Disclaimer of Warranty
THE SOFTWARE, FIRMWARE, HARDWARE DESIGNS, PINOUTS, AND DOCUMENTATION IN THIS REPOSITORY ARE PROVIDED **"AS IS"** AND **"AS AVAILABLE"**, WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE, TITLE, ACCURACY, RELIABILITY, SAFETY, AND NON-INFRINGEMENT. THE AUTHOR(S) AND CONTRIBUTORS MAKE NO REPRESENTATIONS OR WARRANTIES THAT THIS PROJECT WILL MEET YOUR REQUIREMENTS, OPERATE WITHOUT INTERRUPTION OR ERROR, OR BE COMPATIBLE WITH ANY SPECIFIC HARDWARE OR THIRD-PARTY APPLICATION.

### 6. Limitation of Liability
TO THE MAXIMUM EXTENT PERMITTED BY APPLICABLE LAW, IN NO EVENT SHALL THE AUTHOR(S), CONTRIBUTORS, OR MAINTAINERS OF THIS REPOSITORY BE LIABLE FOR ANY CLAIM, DAMAGES, OR OTHER LIABILITY—WHETHER IN AN ACTION OF CONTRACT, TORT (INCLUDING NEGLIGENCE), STRICT LIABILITY, OR OTHERWISE—ARISING FROM, OUT OF, OR IN CONNECTION WITH THE USE, MODIFICATION, OR INABILITY TO USE THIS PROJECT. THIS INCLUDES, WITHOUT LIMITATION, ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, PUNITIVE, OR CONSEQUENTIAL DAMAGES, PERSONAL INJURY, PROPERTY DAMAGE, EQUIPMENT OR HARDWARE DESTRUCTION, DATA LOSS, OR LOSS OF PROFITS, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGES.

---

## License

Copyright (C) 2026 Eric Fossum

This project is licensed under the **GNU General Public License v3.0 (GPL-3.0)**. See the [`LICENSE`](LICENSE) file for the full license text.
