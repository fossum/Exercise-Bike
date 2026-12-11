# Tasks

## 1. CLI, Firmware Resolution, and Tool Discovery

- [x] 1.1 Create `scripts/upload_firmware.py` with `argparse` CLI flags (`[firmware]`, `--env`, `--method`, `--host`, `--port`, `--skip-ble`, `--ble-name`, `--ble-address`, `--ble-timeout`, `--serial-port`, `--baud`, `--full-flash`, `--espota`, `--esptool`, `--dry-run`) and verify `python3 scripts/upload_firmware.py --help` exits `0` with all documented options.
- [x] 1.2 Implement `resolve_firmware_path` (defaulting to `<repo_root>/.pio/build/<env>/firmware.bin` independent of current working directory, or resolving an explicit positional path) and `validate_firmware_file` (rejecting missing, directory, or 0-byte files), and add unit tests in `test/test_upload_firmware.py` verified via `python3 -m unittest`.
- [x] 1.3 Implement `discover_espota`, `discover_esptool`, and `discover_boot_app0` (checking explicit CLI overrides, `PATH` / Python module, and `$PLATFORMIO_CORE_DIR` / `~/.platformio/packages/*`), and add unit tests with mocked directories/PATH in `test/test_upload_firmware.py` verified via `python3 -m unittest`.

## 2. BLE OTA Triggering

- [x] 2.1 Implement `parse_ota_status` and `resolve_ota_target` in `scripts/upload_firmware.py` to parse `IDLE`, `CONNECTING`, `READY <ip> <hostname>.local:<port>`, `UPDATING <pct>%`, `ERROR <reason>`, and `IDLE (err: <reason>)`, and verify edge cases in `test/test_upload_firmware.py` via `python3 -m unittest`.
- [x] 2.2 Implement lazy-imported `bleak` async helper `trigger_ble_ota` (scan by `--ble-name`/`--ble-address`, subscribe + initial read on `e5c4e102-45f2-11e7-9598-0800200c9a66`, write `0x01` to `e5c4e101-45f2-11e7-9598-0800200c9a66` when not already `READY`, wait for `READY` or fail on `ERROR`/timeout, disconnect cleanly before returning, and emit actionable error with install/skip hints when `bleak` is missing), verified with mocked `bleak` client tests in `test/test_upload_firmware.py`.
- [x] 2.3 Add `scripts/requirements-upload.txt` listing `bleak` and verify `pip install --dry-run -r scripts/requirements-upload.txt` or file contents match the documented optional dependency.

## 3. Wi-Fi OTA, USB Serial, and Dry-Run Runners

- [x] 3.1 Implement `build_ota_command` and OTA execution flow in `scripts/upload_firmware.py` (invoking `espota.py` with `-i <host> -p <port> -f <firmware>`, honoring `--skip-ble` defaults `exercise-bike.local:3232` and explicit `--host`/`--port` overrides, streaming output, and propagating exit codes), and add unit tests in `test/test_upload_firmware.py`.
- [x] 3.2 Implement `build_usb_command` and USB serial execution flow in `scripts/upload_firmware.py` (invoking `esptool` with `--chip esp32c6`, optional `--port`, `--baud` default `460800`, `write_flash 0x10000 <firmware>`, plus `--full-flash` writing `0x0000 bootloader.bin`, `0x8000 partitions.bin`, `0xe000 boot_app0.bin`, and `0x10000 <firmware>` with clear errors when companion images are missing), and add unit tests in `test/test_upload_firmware.py`.
- [x] 3.3 Implement `--dry-run` handling across both `ota` and `usb` modes (validating firmware and tools, printing resolved target and `shlex.join(cmd)` without connecting over BLE or flashing, exiting `0`), and add `--dry-run` and non-zero error exit tests in `test/test_upload_firmware.py`.

## 4. Documentation and Integration Verification

- [x] 4.1 Update `README.md` and `docs/wifi-ota.md` to document `scripts/upload_firmware.py` usage (default PlatformIO build path, explicit firmware file argument, OTA with automatic BLE trigger vs `--skip-ble`, USB `--method usb` and `--full-flash`, `--dry-run`, and `scripts/requirements-upload.txt`), and verify all documented flags match `scripts/upload_firmware.py --help`.
- [x] 4.2 Run the full Python unit test suite (`python3 -m unittest discover -s test -p "test_*.py" -v`), verify `scripts/upload_firmware.py --dry-run` commands against dummy/compiled `.bin` and stub tool paths, and run `pio test -e native` (if `pio` is available in the environment) to confirm zero firmware/test regressions.
