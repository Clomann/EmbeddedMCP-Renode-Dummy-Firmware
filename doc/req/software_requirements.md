# Software requirements

How the dummy firmware is built, packaged, released and kept simple. What it does is in
[functional_requirements.md](functional_requirements.md); the design is in
[../design.md](../design.md).

## Platform

| ID | Requirement |
|---|---|
| SR-PLAT-1 | Zephyr, the newest release, pinned exactly in `west.yml` (at handoff `v4.5.1`; check again when starting). |
| SR-PLAT-2 | Zephyr SDK pinned to the matching release (at handoff `v1.0.1`), toolchain `arm-zephyr-eabi` only. |
| SR-PLAT-3 | Board `nucleo_f429zi`. |
| SR-PLAT-4 | It runs in Renode 1.16.1 (the version on the lab server) on the platform `@platforms/boards/stm32f4_discovery-kit.repl`. |
| SR-PLAT-5 | Console on `usart3`, test API on `usart2` (Renode's STM32F4 model has no `usart6`), Ethernet on the `ethernet` MAC. |

## Build

| ID | Requirement |
|---|---|
| SR-BLD-1 | The repo is a west manifest repo (T2). `west.yml` lists only the modules needed (`cmsis`, `hal_stm32`, from step 3 `mcuboot`). |
| SR-BLD-2 | One command builds everything: `west build -b nucleo_f429zi app`, with `--sysbuild` once MCUboot is in (step 3). |
| SR-BLD-3 | `app/VERSION` is the only source of the firmware version (FR-DEV-2). |
| SR-BLD-4 | The build runs in a container on Linux x86_64 and on GitHub Actions; no tools on the developer's Mac are needed. |
| SR-BLD-5 | The same tag gives the same output files. |

## Images

| ID | Requirement |
|---|---|
| SR-IMG-1 | From step 3, MCUboot is the bootloader, with overwrite-only upgrades and its default signing key. |
| SR-IMG-2 | The update image is MCUboot's signed binary. It starts with MCUboot's magic, which EmbeddedMCP checks: offset 0, hex `3db8f396`. |
| SR-IMG-3 | The update image contains the ASCII marker `DUMMYFW_VERSION=X.Y.Z` uncompressed, so EmbeddedMCP reads the version from the file. |
| SR-IMG-4 | The flash image Renode loads is an ELF in steps 1–2 and, from step 3, a hex file with MCUboot and the application. |

## Releases and CI

| ID | Requirement |
|---|---|
| SR-CI-1 | Every push builds the firmware and runs a Renode smoke test: boot, banner (FR-CON-1), one test API command, from step 2 one REST call. |
| SR-CI-2 | A tag `vX.Y.Z` must equal `app/VERSION`, otherwise the release fails. |
| SR-CI-3 | A tag publishes a GitHub release: `dummy-firmware-X.Y.Z.resc` (the Renode machine, `renode/dummy.resc`); in steps 1–2 `dummy-firmware-X.Y.Z.elf`; from step 3 `dummy-firmware-X.Y.Z.hex` (flash image), `dummy-firmware-X.Y.Z.signed.bin` (update image), `dummy-firmware-X.Y.Z.elf` (application, for symbols) and `SHA256SUMS`. |
| SR-CI-4 | Every GitHub Action is pinned to a release. CI needs no secrets. |
| SR-REL-1 | EmbeddedMCP consumes releases only, pinned by URL and SHA-256. There is no submodule and no source dependency. |

## Quality and constraints

| ID | Requirement |
|---|---|
| SR-QA-1 | The application stays small, about 500–700 lines of C, as simple as the Python simulator. |
| SR-QA-2 | One module per interface (console, test API, REST, update); only the device model holds state. |
| SR-QA-3 | No fault-injection options or test knobs in the firmware (FR-DEV-7). |
| SR-QA-4 | Logging is minimal and only on the console UART (FR-CON-6). |
| SR-QA-5 | Each step is accepted when EmbeddedMCP's scenarios pass against the firmware in Renode; the A/B scenario against the Python simulator gives the same results. |
| SR-QA-6 | Nothing in the repo describes a real product; it stays a generic dummy. |

## Legal

| ID | Requirement |
|---|---|
| SR-LIC-1 | Apache-2.0, as Zephyr: `LICENSE` at the top level. |
