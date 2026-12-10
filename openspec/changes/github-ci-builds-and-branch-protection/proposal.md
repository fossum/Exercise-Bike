# Proposal

## Why

The repository currently has no GitHub Actions workflow (`.github/workflows/` does not exist) and `main`'s branch protection does not require any status checks. Firmware builds and native unit tests are only run manually by developers, which risks regressions across the multiple PlatformIO environments (`seeed_xiao_esp32s3`, `seeed_xiao_esp32s3-ota`, `seeed_xiao_esp32c6`, `seeed_xiao_esp32c6-ota`, `esp32-c6-devkitc-1`, `esp32-c6-devkitc-1-ota`, and `native`) and leaves no downloadable pre-built firmware binaries attached to CI runs.

## What Changes

- **GitHub Actions CI Workflow (`.github/workflows/ci.yml`)**:
  - Dynamically discover all defined PlatformIO environments from `platformio.ini` (and lint `platformio.ini` with `pio project config --lint`) so any newly added environment is automatically covered.
  - Run all native unit tests (`pio test -e <native-env>`) in CI.
  - Build every non-native firmware environment (`pio run -e <env>`) in a parallel matrix (`fail-fast: false`) with PlatformIO package caching.
  - Upload compiled firmware artifacts (`firmware.bin`, `bootloader.bin`, `partitions.bin`, and `firmware.elf`) per environment via `actions/upload-artifact`.
  - Provide a single aggregate gate job (`CI`) that fails if any discovery, test, or firmware build job fails or is cancelled.
- **GitHub Branch Protection (`main`)**:
  - Enable `required_status_checks` (`strict: true`, required context: `CI`) on `main` while preserving all existing branch protection settings (`required_pull_request_reviews`, `enforce_admins: true`, `required_linear_history: true`, `allow_force_pushes: false`, `allow_deletions: false`), ensuring feature branches cannot be merged until CI passes.
- **Documentation (`README.md`)**:
  - Add a brief CI & Artifacts section noting the GitHub Actions workflow, downloadable firmware artifacts, and required `CI` merge check.

## Capabilities

### New Capabilities
- `github-ci`: Automated GitHub Actions CI that lints `platformio.ini`, runs native tests, builds every defined PlatformIO firmware environment, uploads per-environment build artifacts, and gates PR merges into `main` via branch protection.

### Modified Capabilities
- None.
