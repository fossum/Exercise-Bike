# Design

## Workflow Architecture (`.github/workflows/ci.yml`)

### Triggers & Concurrency
- **Triggers:**
  - `pull_request` targeting `main`
  - `push` to `main`
  - `workflow_dispatch` (manual runs)
- **Permissions:** Least-privilege `contents: read`.
- **Concurrency:**
  ```yaml
  concurrency:
    group: ci-${{ github.workflow }}-${{ github.ref }}
    cancel-in-progress: ${{ github.ref != 'refs/heads/main' }}
  ```
  Redundant PR pushes cancel superseded runs immediately, while `main` pushes always finish and publish artifacts.

### Job Graph

```
discover (lint + emit firmware_envs & native_envs JSON)
   ├──► test-native (matrix over native_envs: pio test -e <env>)
   └──► build-firmware (matrix over firmware_envs, fail-fast: false: pio run + upload-artifact)
            │
            ▼
         ci-gate (name: "CI", if: always(), verifies discover + test-native + build-firmware == success)
```

1. **`discover` (`ubuntu-latest`)**:
   - Installs PlatformIO (`pip install platformio`).
   - Runs `pio project config --lint` to catch syntax or key errors in `platformio.ini`.
   - Parses `pio project config --json-output` with Python to split `[env:*]` entries into:
     - `firmware_envs`: environments where `platform != "native"` (currently 6 environments: `seeed_xiao_esp32s3`, `seeed_xiao_esp32s3-ota`, `seeed_xiao_esp32c6`, `seeed_xiao_esp32c6-ota`, `esp32-c6-devkitc-1`, `esp32-c6-devkitc-1-ota`).
     - `native_envs`: environments where `platform == "native"` (currently `native`).
   - Fails fast if either list is empty.

2. **`test-native` (`ubuntu-latest`, `needs: [discover]`)**:
   - Runs `pio test -e ${{ matrix.env }}` for each discovered native environment.
   - Caches `~/.cache/pip` and `~/.platformio` keyed on `platformio.ini` hash.

3. **`build-firmware` (`ubuntu-latest`, `needs: [discover]`, `strategy.fail-fast: false`)**:
   - Runs in parallel across all discovered `firmware_envs`.
   - Caches `~/.cache/pip`, `~/.platformio/packages`, and `~/.platformio/platforms` keyed on `${{ runner.os }}-pio-${{ hashFiles('platformio.ini') }}` (with restore-keys fallback) to avoid re-downloading ESP32 toolchains on every run.
   - Runs `pio run -e ${{ matrix.env }}`.
   - Uploads artifacts with `actions/upload-artifact@v4`:
     - `name: firmware-${{ matrix.env }}`
     - `path`:
       - `.pio/build/${{ matrix.env }}/*.bin` (`firmware.bin`, `bootloader.bin`, `partitions.bin`)
       - `.pio/build/${{ matrix.env }}/firmware.elf`
     - `if-no-files-found: error`
     - `retention-days: 30`

4. **`ci-gate` (`name: CI`, `ubuntu-latest`, `needs: [discover, test-native, build-firmware]`, `if: always()`)**:
   - Checks that `needs.discover.result == 'success'`, `needs.test-native.result == 'success'`, and `needs.build-firmware.result == 'success'`.
   - Using a single aggregate gate job avoids coupling GitHub branch protection to individual matrix job names, so adding or renaming environments in `platformio.ini` never leaves stale required checks on `main`.

## Branch Protection on `main`

Current observed `main` branch protection on `fossum/Exercise-Bike`:
- `required_pull_request_reviews` (`required_approving_review_count: 0`)
- `enforce_admins: true`
- `required_linear_history: true`
- `allow_force_pushes: false`
- `allow_deletions: false`
- `required_status_checks`: **not configured**

During implementation, we will configure `required_status_checks` on `main` via GitHub REST API (`PUT /repos/fossum/Exercise-Bike/branches/main/protection` or `POST /repos/fossum/Exercise-Bike/branches/main/protection/required_status_checks`):
- `strict: true` (require branch to be up to date with `main` before merging)
- `contexts: ["CI"]`
- Preserve all existing protection flags unchanged.
