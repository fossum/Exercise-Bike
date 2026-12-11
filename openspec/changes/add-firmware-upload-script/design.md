# Design

## Context

See [proposal.md](proposal.md) for motivation and [specs/firmware-upload-script/spec.md](specs/firmware-upload-script/spec.md) for behavioral requirements.

Key repository facts shaping the design:
- `platformio.ini` defines `default_envs = esp32-c6-devkitc-1` and `esp32-c6-devkitc-1-ota` (`upload_protocol = espota`, `upload_port = exercise-bike.local`, `upload_flags = --port=3232`).
- PlatformIO writes compiled outputs to `.pio/build/<env>/firmware.bin`, with `.pio/build/esp32-c6-devkitc-1/idedata.json` specifying `application_offset = 0x10000` and companion images `bootloader.bin` (`0x0000`), `partitions.bin` (`0x8000`), and Arduino framework `boot_app0.bin` (`0xe000`).
- `include/wifi_ota.h` and `openspec/specs/wifi-ota/spec.md` define the BLE Maintenance/OTA GATT service on `ECHEX-5s-109843`:
  - Service UUID: `e5c4e100-45f2-11e7-9598-0800200c9a66`
  - Control UUID: `e5c4e101-45f2-11e7-9598-0800200c9a66` (accepts `0x01` / `START` / `1`)
  - Status UUID: `e5c4e102-45f2-11e7-9598-0800200c9a66` (UTF-8 strings: `IDLE`, `CONNECTING`, `READY <ip> <hostname>.local:<port>`, `UPDATING <pct>%`, `ERROR <reason>`, `IDLE (err: <reason>)`)
  - Local-LAN `espota` runs unauthenticated on port `3232`.

## Goals / Non-Goals

**Goals:**
- Provide a single cross-platform Python 3 script (`scripts/upload_firmware.py`) that uploads compiled `.bin` files directly without invoking PlatformIO's build pipeline.
- Work cleanly from any current working directory by resolving the default build path relative to the repository root (`Path(__file__).resolve().parent.parent`).
- Keep standard-library-only execution working for `--method usb`, `--method ota --skip-ble`, `--dry-run`, and all unit tests, treating `bleak` as an optional runtime dependency only needed for automatic BLE OTA triggering.
- Structure pure parsing, path resolution, tool discovery, and command-building logic so `test/test_upload_firmware.py` can exercise them under `python3 -m unittest` without hardware or `bleak` installed.

**Non-Goals:**
- Automatically compiling or rebuilding firmware before uploading (PlatformIO `pio run` remains the build tool).
- Modifying ESP32-C6 firmware, `platformio.ini`, or the BLE Maintenance/OTA GATT protocol.
- Bundling vendored copies of `espota.py` or `esptool.py` into the repository.

## Decisions

### 1. CLI Argument Structure & Defaults

| Argument | Default | Description |
| --- | --- | --- |
| `firmware` (positional, optional) | `<repo_root>/.pio/build/<env>/firmware.bin` | Path to firmware `.bin` to upload |
| `--env` | `esp32-c6-devkitc-1` | PlatformIO build environment used when `firmware` is omitted |
| `--method` | `ota` | Upload transport: `ota` (Wi-Fi `espota`) or `usb` (serial `esptool`) |
| `--host` | `None` (resolved to BLE IP, or `exercise-bike.local` with `--skip-ble`) | OTA target IP or mDNS hostname |
| `--port` | `None` (resolved to BLE port, or `3232` with `--skip-ble`) | OTA TCP/UDP port (`1..65535`) |
| `--skip-ble` | `False` | Skip BLE OTA activation and target `--host`/`--port` directly |
| `--ble-name` | `ECHEX-5s-109843` | BLE advertised device name to scan for |
| `--ble-address` | `None` | Optional BLE MAC/UUID address (skips name scan when provided) |
| `--ble-timeout` | `45.0` | Timeout in seconds waiting for BLE connect + `READY` status |
| `--serial-port` | `None` (let `esptool` auto-detect) | Serial device path (e.g. `/dev/ttyACM0`, `COM3`) for `--method usb` |
| `--baud` | `460800` | Serial baud rate for `--method usb` |
| `--full-flash` | `False` | In `usb` mode, also flash `bootloader.bin`, `partitions.bin`, and `boot_app0.bin` |
| `--espota` | `None` | Explicit path to `espota.py` |
| `--esptool` | `None` | Explicit path to `esptool` / `esptool.py` |
| `--dry-run` | `False` | Validate inputs/tools and print resolved target & command without BLE/flashing |

*Alternative considered*: Invoking `pio run -t upload --upload-port ...` instead of `espota.py`/`esptool`. Rejected because PlatformIO always evaluates the build graph and does not support flashing an arbitrary external `.bin` path passed on the command line.

### 2. Firmware Path Resolution & Validation

- Compute `REPO_ROOT = Path(__file__).resolve().parent.parent`.
- If `firmware` is omitted, resolve `REPO_ROOT / ".pio" / "build" / args.env / "firmware.bin"`.
- If `firmware` is provided, expand user (`~`) and resolve relative to the caller's current working directory (`Path(firmware).expanduser().resolve()`).
- Validate `path.is_file()` and `path.stat().st_size > 0` before any BLE or tool invocation.

### 3. BLE OTA Trigger State Machine (`ota` without `--skip-ble`)

`bleak` is imported lazily inside the BLE helper so `--skip-ble`, `--method usb`, `--dry-run`, and unit tests work without `bleak` installed. If `import bleak` raises `ImportError`, exit with a clear message recommending `pip install -r scripts/requirements-upload.txt` or `--skip-ble`.

Async flow:
1. **Locate device**: If `--ble-address` is set, connect directly (or via `BleakScanner.find_device_by_address`); otherwise scan with `BleakScanner.find_device_by_name(ble_name, timeout=...)`.
2. **Subscribe & inspect initial state**: Connect with `BleakClient`, subscribe to notifications on Status (`e5c4e102-45f2-11e7-9598-0800200c9a66`), and immediately perform an initial GATT read on Status (notification + read fallback ensures an already-active `READY` state is observed even if no transition notification occurs).
3. **Parse status strings**: Pure parser `parse_ota_status(raw: str)` matches:
   - `^READY\s+(\S+)\s+(\S+):(\d+)$` → extracts `ip`, `hostname`, `port`
   - `^ERROR\s+(.+)$` or `^IDLE\s+\(err:\s*(.+)\)$` → terminal failure for the current attempt
   - `IDLE`, `CONNECTING`, `UPDATING ...` → non-terminal states
4. **Trigger if needed**: If initial Status is not `READY` (e.g., `IDLE`), write `b"\x01"` to Control (`e5c4e101-45f2-11e7-9598-0800200c9a66`) with response (`response=True`, falling back if needed), then await notifications (with periodic read polling every ~1s as a BlueZ/macOS notification fallback) until `READY` is observed, an `ERROR`/`IDLE (err: ...)` occurs, or `--ble-timeout` expires.
5. **Disconnect before upload**: Always stop notifications and exit the `BleakClient` context manager cleanly before launching `espota.py`, minimizing 2.4 GHz BLE/Wi-Fi contention and freeing the GATT link.
6. **Target precedence**: Use CLI `--host` if explicitly provided, otherwise BLE-reported `ip` (or `exercise-bike.local` when `--skip-ble` is set); use CLI `--port` if explicitly provided, otherwise BLE-reported `port` (or `3232` when `--skip-ble` is set). Preferring the BLE-reported IP over `.local` avoids mDNS resolution issues on networks where mDNS is unreliable.

### 4. External Tool Discovery Strategy

All discovery functions accept optional explicit override paths and environment/filesystem roots so unit tests can mock them deterministically:
- **PlatformIO Core directory**: `$PLATFORMIO_CORE_DIR` if set, otherwise `Path.home() / ".platformio"`.
- **`espota.py` discovery order**:
  1. `--espota` CLI path (validated to exist)
  2. `shutil.which("espota.py")`
  3. Glob `<platformio_core_dir>/packages/framework-arduinoespressif32*/tools/espota.py` (pick first/latest existing match)
- **`esptool` discovery order**:
  1. `--esptool` CLI path (validated to exist; run via `[sys.executable, path]` if `.py`, else direct executable)
  2. Current interpreter module check (`importlib.util.find_spec("esptool") is not None` → `[sys.executable, "-m", "esptool"]`)
  3. `shutil.which("esptool.py")` or `shutil.which("esptool")`
  4. Glob `<platformio_core_dir>/packages/tool-esptoolpy*/esptool.py` (`[sys.executable, path]`)

### 5. Upload Command Construction

- **Wi-Fi OTA (`espota`)**:
  `[sys.executable, str(espota_path), "-i", host, "-p", str(port), "-f", str(firmware_path)]`
  (Unauthenticated, matching `wifi-ota` spec; note: `espota.py` uses `--auth` only when password-protected, which this firmware disables).
- **USB serial (`esptool`)**:
  Base prefix: `<esptool_cmd> + ["--chip", "esp32c6"] + (["--port", serial_port] if serial_port else []) + ["--baud", str(baud), "write_flash"]`
  - **Default (app-only)**: appends `["0x10000", str(firmware_path)]` — ideal for flashing any standalone compiled `.bin` onto a board already partitioned with `default_8MB.csv`.
  - **`--full-flash`**: resolves `bootloader.bin` and `partitions.bin` from `firmware_path.parent`, and `boot_app0.bin` from `<platformio_core_dir>/packages/framework-arduinoespressif32*/tools/partitions/boot_app0.bin`, failing clearly with the missing filename(s) if any are absent. Appends `["0x0000", bootloader, "0x8000", partitions, "0xe000", boot_app0, "0x10000", str(firmware_path)]`.
- **`--dry-run`**: Validates the firmware file and resolves the upload tool (and `--full-flash` images if requested), prints the resolved firmware path, target host/port or serial settings, and shell-quoted command (`shlex.join(cmd)`), and exits `0` without initiating BLE discovery or executing the subprocess.

### 6. Module Structure & Testability

Keep `scripts/upload_firmware.py` self-contained in one file with clean pure functions (`resolve_firmware_path`, `validate_firmware_file`, `parse_ota_status`, `discover_espota`, `discover_esptool`, `discover_boot_app0`, `build_ota_command`, `build_usb_command`, `resolve_ota_target`, `parse_args`, `main`) and an async BLE trigger wrapper (`trigger_ble_ota`).

`test/test_upload_firmware.py` imports `scripts/upload_firmware.py` and runs under standard `python3 -m unittest` using `tempfile.TemporaryDirectory` and `unittest.mock` so all requirements (except live hardware RF/serial flashing) are verified cleanly in CI and sandboxed environments.

## Risks / Trade-offs

- **Optional `bleak` dependency** → Mitigated by lazy import, a dedicated `scripts/requirements-upload.txt`, clear installation instructions on `ImportError`, and `--skip-ble` fallback when OTA mode is triggered manually.
- **`--dry-run` in `ota` mode without `--skip-ble` skips live BLE** → Mitigated by clearly printing the fallback/override target and noting that BLE triggering is skipped in dry-run mode, keeping `--dry-run` safe and offline-testable.
- **`espota.py` / `esptool` located outside `PATH`** → Mitigated by inspecting `$PLATFORMIO_CORE_DIR` and `~/.platformio/packages/*` automatically plus providing explicit `--espota` / `--esptool` overrides.
- **`--full-flash` on standalone `.bin` files** → Mitigated by defaulting USB mode to app-only `0x10000` (matching `default_8MB.csv` partition layout) and emitting a clear error listing any missing companion image when `--full-flash` is requested.
