# Exercise Bike Resistance Controller — Wi-Fi OTA Updates

On-demand, BLE-triggered Wi-Fi Over-The-Air (OTA) firmware updates (`espota` over mDNS) for the ESP32-C6 exercise bike resistance controller.

Wi-Fi remains completely off (`WIFI_OFF`) at boot and during normal workouts so there is no 2.4 GHz radio contention with BLE (`Echelon`, `FTMS`, `CPS`, `CSC`). When an update is needed, OTA mode is activated over BLE, locking down the resistance motor while firmware is transferred wirelessly.

> Hardware wiring and pin assignments are documented in [docs/pinouts.md](pinouts.md).

---

## How It Works

1. **Normal operation (`IDLE`)**: Wi-Fi is off. The controller advertises its BLE fitness services as `ECHEX-5s-109843` and runs the 10 ms resistance control loop.
2. **BLE trigger (`CONNECTING` → `READY`)**: Writing a start command to the BLE Maintenance/OTA Control characteristic stops and locks out the resistance motor, connects to the compile-time Wi-Fi network, starts mDNS (`<hostname>.local`) and the unauthenticated `ArduinoOTA` (`espota`) listener on port `3232`, and notifies subscribers with `READY <ip> <hostname>.local:<port>`.
3. **Wireless upload (`UPDATING`)**: PlatformIO pushes the firmware binary over Wi-Fi (`pio run -e esp32-c6-devkitc-1-ota -t upload`), emitting progress milestones (`0%`, every `10%`, `100%`) before rebooting into the new OTA partition.
4. **Boot verification & rollback**: The firmware defers ESP32-C6 OTA image confirmation (`verifyRollbackLater()`) until peripheral, BLE, and OTA initialization finish in `setup()`, then calls `esp_ota_mark_app_valid_cancel_rollback()`. If a bad image fails before completing `setup()`, the bootloader automatically rolls back to the previous working slot on reset.
5. **Clean teardown**: Cancelling via BLE, hitting the `OTA_TIMEOUT_MS` inactivity timer, failing Wi-Fi association, or hitting an OTA error stops `ArduinoOTA`/mDNS, turns Wi-Fi off, resynchronizes the controller to the physical potentiometer position, and returns to `IDLE` without requiring a reboot.

---

## Compile-Time Configuration

Wi-Fi and OTA settings are provided at compile time via `-D` build flags (with no secrets committed to git).

| Build Flag | Required | Default | Description |
| --- | --- | --- | --- |
| `OTA_WIFI_SSID` | Paired with password | *(unset)* | Wi-Fi SSID string literal (must be non-empty when set). |
| `OTA_WIFI_PASSWORD` | Paired with SSID | *(unset)* | Wi-Fi password string literal (`""` allowed for open networks). |
| `OTA_HOSTNAME` | No | `"exercise-bike"` | mDNS hostname (`<hostname>.local`). Must be non-empty. |
| `OTA_PORT` | No | `3232` | `espota` UDP/TCP port (`1..65535`). |
| `OTA_TIMEOUT_MS` | No | `300000` | Inactivity timeout in `READY` state before turning Wi-Fi off (ms). |
| `OTA_WIFI_CONNECT_TIMEOUT_MS` | No | `30000` | Maximum wait for Wi-Fi STA association (ms). |

- **Omitting credentials**: If neither `OTA_WIFI_SSID` nor `OTA_WIFI_PASSWORD` is defined, the project builds cleanly with `OTA_ENABLED=0` (Wi-Fi and the BLE OTA service are omitted).
- **Invalid config**: Defining only one of `OTA_WIFI_SSID` / `OTA_WIFI_PASSWORD`, an empty `OTA_WIFI_SSID` or `OTA_HOSTNAME`, or an out-of-range `OTA_PORT` fails at compile time.
- **Authentication**: Local-LAN `espota` does not use an OTA password; exposure is limited by on-demand BLE activation and `OTA_TIMEOUT_MS`.

### Option A: Local `platformio_override.ini` (Recommended)

Copy the tracked template [platformio_override.ini.example](../platformio_override.ini.example) to `platformio_override.ini` (already listed in `.gitignore`):

```ini
[env:esp32-c6-devkitc-1]
build_flags =
    -DOTA_WIFI_SSID=\"YourWiFiSSID\"
    -DOTA_WIFI_PASSWORD=\"YourWiFiPassword\"
    ; Optional overrides:
    ; -DOTA_HOSTNAME=\"exercise-bike\"
    ; -DOTA_PORT=3232
    ; -DOTA_TIMEOUT_MS=300000
    ; -DOTA_WIFI_CONNECT_TIMEOUT_MS=30000
```

`platformio.ini` loads `platformio_override.ini` via `extra_configs`, and `[env:esp32-c6-devkitc-1-ota]` automatically inherits `build_flags` from `[env:esp32-c6-devkitc-1]`.

### Option B: Command-Line `PLATFORMIO_BUILD_FLAGS`

```bash
PLATFORMIO_BUILD_FLAGS='-DOTA_WIFI_SSID=\"YourWiFiSSID\" -DOTA_WIFI_PASSWORD=\"YourWiFiPassword\"' \
  pio run -e esp32-c6-devkitc-1-ota -t upload
```

---

## First-Time USB Flash (Required Once)

[platformio.ini](../platformio.ini) uses `board_build.partitions = default_8MB.csv` (dual `0x330000` / ~3.19 MiB `app0`/`app1` OTA slots) instead of the smaller `default.csv` layout. Because partition offsets changed, **flash the OTA-enabled build once over USB serial** before using wireless OTA:

```bash
pio run -e esp32-c6-devkitc-1 -t upload
```

---

## Triggering & Uploading an OTA Update

### 1. BLE Maintenance/OTA GATT Service

Connect to **`ECHEX-5s-109843`** with a BLE GATT client (e.g., nRF Connect) and open the Maintenance/OTA service (discovered via GATT; not included in the 31-byte legacy advertising PDUs):

- **Service UUID**: `e5c4e100-45f2-11e7-9598-0800200c9a66`
- **Control Characteristic** (`e5c4e101-45f2-11e7-9598-0800200c9a66`, `Write` / `Write Without Response`):
  - **Start OTA**: `0x01` (byte) or `"START"` / `"1"` (UTF-8, case-insensitive, optional `\r`/`\n`)
  - **Cancel OTA**: `0x00` (byte) or `"STOP"` / `"CANCEL"` / `"0"` (ignored once a flash write is active in `UPDATING`)
- **Status Characteristic** (`e5c4e102-45f2-11e7-9598-0800200c9a66`, `Read` / `Notify`):
  - `IDLE` — Wi-Fi off, normal operation
  - `CONNECTING` — Associating with Wi-Fi STA
  - `READY <ip> <hostname>.local:<port>` — Waiting for `espota` upload
  - `UPDATING <pct>%` — Writing firmware (`0%`, every `10%`, `100%`)
  - `ERROR <reason>` followed by `IDLE (err: <reason>)` — Failed attempt (Wi-Fi turned off; ready to retry via BLE without rebooting)

> OTA mode remains active if the triggering BLE client disconnects so you can trigger from a phone and upload from a laptop.

### 2. Push Firmware Over Wi-Fi

Once Status reports `READY <ip> exercise-bike.local:3232`:

```bash
pio run -e esp32-c6-devkitc-1-ota -t upload
```

If you changed `OTA_HOSTNAME` or `OTA_PORT`, or if mDNS is unavailable on your network, override `upload_port` / `upload_flags` in `platformio_override.ini` or on the CLI:

```bash
pio run -e esp32-c6-devkitc-1-ota -t upload --upload-port 192.168.0.195
```

---

## Motor Safety Behavior

- Entering OTA mode immediately stops the motor, disables automatic resistance control, and cancels any active FTMS ERG or Simulation mode.
- While OTA mode is active (`CONNECTING`, `READY`, or `UPDATING`), rotary encoder turns, Echelon `0xB1` commands, FTMS Control Point resistance commands, and serial `'f'`/`'r'` drive commands are ignored.
- Exiting OTA mode without a reboot (via BLE cancel, timeout, or error) re-reads and clamps the potentiometer ADC (`400..1920`), resynchronizes the encoder level and `targetADC`, and leaves the motor stationary until a new input arrives.

---

## Verification & Tests

Run the native unit test suite (including `test_wifi_ota` covering command parsing, queue bounds, state transitions, timeouts, cancel lockout, disconnect persistence, and error recovery):

```bash
pio test -e native
```

Build the default (`OTA_ENABLED=0`) firmware without credentials:

```bash
pio run -e esp32-c6-devkitc-1
```

---

## Standalone Firmware Upload Script (`scripts/upload_firmware.py`)

Use [`scripts/upload_firmware.py`](../scripts/upload_firmware.py) to upload an already-compiled `.bin` file (defaulting to `.pio/build/esp32-c6-devkitc-1/firmware.bin`, or any positional path) without re-running PlatformIO's build pipeline:

```bash
# Optional: install bleak once for automatic BLE OTA triggering
pip install -r scripts/requirements-upload.txt

# Wi-Fi OTA: scan & trigger BLE OTA on ECHEX-5s-109843, wait for READY, then run espota.py
python3 scripts/upload_firmware.py

# Wi-Fi OTA when the bike is already in READY mode (no bleak required)
python3 scripts/upload_firmware.py --skip-ble --host exercise-bike.local --port 3232

# Upload an arbitrary .bin over USB serial (app-only at 0x10000, or --full-flash for bootloader/partitions)
python3 scripts/upload_firmware.py path/to/firmware.bin --method usb
python3 scripts/upload_firmware.py --method usb --full-flash --serial-port /dev/ttyACM0

# Inspect resolved firmware path, target, and exact command without BLE or flashing
python3 scripts/upload_firmware.py --dry-run
```

Run `python3 scripts/upload_firmware.py --help` for all options (`--env`, `--ble-name`, `--ble-address`, `--ble-timeout`, `--baud`, `--espota`, `--esptool`).

Run the Python script unit tests with:

```bash
python3 -m unittest discover -s test -p "test_*.py" -v
```
