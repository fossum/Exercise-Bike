# github-ci Specification

## ADDED Requirements

### Requirement: Automatic discovery and linting of all PlatformIO environments
The GitHub Actions CI workflow (`.github/workflows/ci.yml`) SHALL lint `platformio.ini` using `pio project config --lint` and dynamically discover all defined `[env:*]` environments via `pio project config --json-output`, partitioning them into native test environments (`platform == "native"`) and firmware build environments (`platform != "native"`).

#### Scenario: Running CI on a pull request or push to main
- **WHEN** a pull request targeting `main` is opened/synchronized, a commit is pushed to `main`, or the workflow is manually triggered via `workflow_dispatch`
- **THEN** the `discover` job lints `platformio.ini` and outputs every defined firmware environment (`seeed_xiao_esp32s3`, `seeed_xiao_esp32s3-ota`, `seeed_xiao_esp32c6`, `seeed_xiao_esp32c6-ota`, `esp32-c6-devkitc-1`, `esp32-c6-devkitc-1-ota`) and native test environment (`native`)

#### Scenario: Adding a new board environment to platformio.ini
- **WHEN** a future change adds a new `[env:<board>]` section to `platformio.ini`
- **THEN** CI automatically discovers and builds that environment without requiring edits to `.github/workflows/ci.yml`

### Requirement: Native unit test execution in CI
The CI workflow SHALL execute `pio test -e <env>` for every discovered native environment and fail the CI run if any unit test fails.

#### Scenario: Native tests pass on a healthy branch
- **WHEN** the `test-native` job runs on a PR whose native unit tests all succeed
- **THEN** the `test-native` job succeeds

#### Scenario: Native test regression blocks CI
- **WHEN** any test case in `pio test -e native` fails
- **THEN** the `test-native` job fails and causes the aggregate `CI` gate job to fail

### Requirement: Firmware compilation and artifact archival for all environments
The CI workflow SHALL compile every discovered firmware environment in a matrix job (`fail-fast: false`) using `pio run -e <env>` and upload each environment's compiled binaries (`*.bin` and `firmware.elf` under `.pio/build/<env>/`) as a named GitHub Actions artifact (`firmware-<env>`) with non-empty verification (`if-no-files-found: error`).

#### Scenario: All firmware environments build and upload artifacts
- **WHEN** the `build-firmware` matrix runs across all discovered firmware environments
- **THEN** each environment compiles cleanly and uploads a `firmware-<env>` artifact containing `firmware.bin`, `bootloader.bin`, `partitions.bin`, and `firmware.elf`

#### Scenario: One firmware environment fails while others continue
- **WHEN** one board environment fails to compile
- **THEN** remaining matrix jobs still complete (`fail-fast: false`) so all build errors are visible, and the aggregate `CI` gate job fails

### Requirement: Required CI status check blocks merging feature branches into main
The workflow SHALL expose a single aggregate gate job named `CI` (`needs: [discover, test-native, build-firmware]`, `if: always()`) that succeeds if and only if all upstream jobs succeed. The `main` branch protection rule on GitHub SHALL require the `CI` status check (`strict: true`) before any pull request can be merged, while preserving all existing branch protection rules (`required_pull_request_reviews`, `enforce_admins`, `required_linear_history`, no force pushes, no deletions).

#### Scenario: Feature branch PR with failing or pending CI cannot merge
- **WHEN** a pull request from a feature branch into `main` has a pending or failing `CI` check
- **THEN** GitHub blocks merging the pull request until `CI` passes and the branch is up to date with `main`

#### Scenario: Feature branch PR with passing CI is mergeable
- **WHEN** all discovered native tests and firmware builds pass on an up-to-date feature branch PR
- **THEN** the `CI` gate job reports success and satisfies the `main` branch protection required status check
