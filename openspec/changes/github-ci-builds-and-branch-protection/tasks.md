# Tasks

- [x] 1.1 Create `.github/workflows/ci.yml` with `discover` (lint + dynamic PlatformIO environment discovery), `test-native`, `build-firmware` (parallel matrix across all non-native environments with PlatformIO caching and `actions/upload-artifact@v4` for `*.bin` and `firmware.elf`), and the aggregate `CI` gate job.
- [x] 1.2 Add a concise CI & Firmware Artifacts note to `README.md` documenting the GitHub Actions workflow, downloadable per-environment artifacts, and required `CI` check for PRs.
- [x] 1.3 Validate the workflow locally (YAML syntax check, environment discovery script check against `pio project config --json-output`, and `pio project config --lint`).
- [x] 1.4 Push the workflow on a feature branch, open a PR against `main`, and verify the GitHub Actions run passes for `discover`, `test-native`, all 6 `build-firmware` environments (with artifacts uploaded), and the `CI` gate job.
- [x] 1.5 Enable `required_status_checks` (`strict: true`, `contexts: ["CI"]`) on `fossum/Exercise-Bike`'s `main` branch protection while preserving all existing protection settings, and verify via `gh api repos/fossum/Exercise-Bike/branches/main/protection`.
