# Dummy firmware for EmbeddedMCP's Renode bench: handoff and design

Handoff document, 2026-12-23. It is written for the session that builds this firmware; it
assumes no context from the session that planned it. The requirements are in
[req/functional_requirements.md](req/functional_requirements.md) (FR-...) and
[req/software_requirements.md](req/software_requirements.md) (SR-...).

## 1. Purpose

EmbeddedMCP is a generic
automation layer for embedded integration tests: build, flash, console, device APIs (REST, text commands), software update and bench instruments, driven by an
MCP server, a pytest plugin and a CLI.

Its own regression tests run today against a **Python dummy device simulator**
(`src/embedmcp/simulators/dummy_device/`), with `dummy` backends that only pretend to flash and
reset. This repo replaces that simulator with **real firmware running in Renode**: a small
Zephyr application that implements exactly the same device contract. Then every scenario goes
through EmbeddedMCP's real backends and transports: flash and reset through Renode's monitor,
console and test API over UARTs, REST over simulated Ethernet, and the update over REST with
MCUboot.

The firmware exists only to exercise EmbeddedMCP. It doesn't resemble any product and must stay
as simple as the Python simulator: no fault knobs; faults are applied from outside (Renode can
pause the CPU, cut the network, corrupt flash).

Background, all in the EmbeddedMCP repo:

- `doc/design_decisions/0002-renode-virtual-bench.md`: why Renode, why Zephyr, the three stages,
  the spike results (Renode 1.16.1, TAP from a container)
- `PLAN.md`, milestone M8 (stage 1 done, this is stage 2)
- `src/embedmcp/bench/backends/renode/__init__.py`: the `renode` backend
- `profiles/targets/zephyr-shell-renode.yaml`, `profiles/benches/renode.yaml`: the stage-1
  target (Zephyr's public `shell_module`), the template for the new target
- `tests/integration/test_renode.py`: how the stage-1 test runs against a real Renode

## 2. Decisions

Made with the maintainer before step 1:

- Own repo, **no submodule** in EmbeddedMCP. EmbeddedMCP's tests pin a released image by URL and
  SHA-256, as `test_renode.py` pins Zephyr's `shell_module` today. A firmware change reaches
  EmbeddedMCP as a pin bump; two releases make an A/B pair.
- License **Apache-2.0** (same as Zephyr).
- Zephyr: the **newest release**. At handoff that is `v4.5.1`, Zephyr SDK `v1.0.1`; check again
  when starting and pin exact versions.
- Board `nucleo_f429zi` (section 4.2).
- Work in three steps (section 7); each ends with an EmbeddedMCP scenario passing against the
  firmware in Renode.

## 3. Ground rules

- **Don't push** this repo until the maintainer says so. Commit locally: Conventional Commits,
  the smallest semantically coherent change per commit, no attribution or co-author lines.
- Keep everything **generic**: nothing that describes a real product, here or in EmbeddedMCP's
  architecture docs. The IAP endpoint shape (FR-IAP) is already part of EmbeddedMCP's generic
  dummy profile, so it's fine.
- Tests: prefer few end-to-end and A/B scenarios over many unit tests.

## 4. Design

### 4.1 Repo layout

```
EmbeddedMCP-Renode-Dummy-Firmware/
├── README.md            what it is, links to doc/, build, run in Renode, release
├── LICENSE              Apache-2.0
├── AGENTS.md            commands and rules for agents (short; points to doc/)
├── doc/
│   ├── design.md        this document
│   └── req/             functional_requirements.md, software_requirements.md
├── west.yml             manifest (T2: this repo is the manifest repo): zephyr pinned, name-allowlist
│                        with only the modules needed (cmsis, hal_stm32, from step 3 mcuboot)
├── app/
│   ├── CMakeLists.txt
│   ├── VERSION          Zephyr's app version file; the single source of the version
│   ├── prj.conf
│   ├── sysbuild.conf    step 3: SB_CONFIG_BOOTLOADER_MCUBOOT=y
│   ├── sysbuild/mcuboot.conf   step 3: overwrite-only upgrade
│   ├── boards/nucleo_f429zi.overlay   test API UART, partitions (step 3)
│   └── src/
│       ├── main.c       start-up, version marker, banner
│       ├── device.c/.h  the device model (FR-DEV)
│       ├── line_shell.c/.h   line assembly and dispatch over a UART; used by both shells
│       ├── console.c    the console commands (FR-CON)
│       ├── test_api.c   test API commands and events (FR-API)
│       ├── rest.c       step 2: /api/* (FR-REST)
│       └── iap.c        step 3: /iap/* (FR-IAP)
├── renode/
│   ├── dummy.resc       the machine for humans and CI (same commands as EmbeddedMCP's profile)
│   └── smoke.robot      Renode's Robot Framework test
└── .github/workflows/build.yml
```

One module per interface, all reading and changing the model in `device.c` only (SR-QA-1,
SR-QA-2).

### 4.2 Platform

- Zephyr board `nucleo_f429zi`; Renode platform `@platforms/boards/stm32f4_discovery-kit.repl`
  (Renode has no F429 Nucleo file; its own test runs Zephyr's `echo_server` for
  `nucleo_f429zi` on this platform, and the spike on 2026-12-22 reached it over a TAP).
- Renode's `stm32f4.repl` has `usart1`, `usart2`, `usart3`, `uart4`, `uart5`, `ethernet`
  (`SynopsysEthernetMAC`), `flash` with `STM32F4_FlashController`. It has **no `usart6`**.
- Console on `usart3` (the board's default console). Test API on `usart2`: enable it in the
  overlay with any valid pinctrl; Renode ignores pins.
- Check early that the newest Zephyr's STM32 Ethernet driver still works with Renode's MAC model:
  the `echo_server` image Renode tests is built with an older Zephyr. If it doesn't, try Zephyr's
  `samples/net/sockets/echo_server` with the new version first to separate driver problems from
  application problems.

### 4.3 UARTs and shells

Both shells are the same small line shell (`line_shell.c`), not the Zephyr shell: the Zephyr
shell's echo, prompt handling and error texts don't match the contract (`ERR <n> ...`, no echo).
Use the UART interrupt or async API with a ring buffer; a work item or thread assembles lines
and dispatches them. `\r` or `\n` ends a line; an empty line after `\r` answers the prompt (see
`LineShell._on_input`). Write replies in one piece per line, so events from the measurement timer
never split a reply: guard writes with a mutex.

Zephyr's console and log backend stay on `usart3` but quiet (`CONFIG_LOG_DEFAULT_LEVEL` low, no
log on `usart2`). Disable the Zephyr shell.

### 4.4 Networking and REST

- Static configuration: `CONFIG_NET_CONFIG_SETTINGS=y`, `CONFIG_NET_CONFIG_MY_IPV4_ADDR=
  "192.0.2.1"`, netmask `255.255.255.0`, gateway `192.0.2.2`, IPv4 and TCP only, fixed MAC (no
  random MAC between boots, so ARP caches on the host side stay valid).
- Zephyr's HTTP server (`CONFIG_HTTP_SERVER`, `HTTP_SERVICE_DEFINE` on port 80, dynamic resources
  per path). Use the response context to set status codes (204, 400, 404) and the content type.
  JSON: `snprintf` is enough for these flat objects; parse the `PUT /api/mode` body with Zephyr's
  JSON library or a minimal check.
- At least 3 concurrent clients, so `/iap/status` answers during an upload.
- Renode connects the MAC to a switch and the switch to `tap0` (4.6); other hosts reach the
  firmware through a port forward on Renode's host, e.g. `renode:8080 → 192.0.2.1:80`.

### 4.5 MCUboot and the update

- Sysbuild with MCUboot; **overwrite-only** upgrade (`CONFIG_BOOT_UPGRADE_ONLY=y`): the STM32F4's
  uneven sector sizes make swap modes awkward, and the contract needs no revert. The application
  doesn't need to confirm images.
- Partitions in the overlay: boot, slot0 and slot1 of equal size on 128 KB sectors of the
  2 MB flash (e.g. 128 KB boot, 2 × 768 KB slots); keep the application well below a slot.
- Default signing key from MCUboot is fine (FR-NO-3); the build's `zephyr.signed.bin`
  is the update image, the merged hex the flash image.
- `iap.c`:
  - prepare: `boot_erase_img_bank(slot1)` (or `flash_area_erase`)
  - upload: `flash_img_init` / `flash_img_buffered_write` per received chunk, the counter after
    each flash write; the final flush when `Content-Length` is reached
  - verify: read the header with `boot_read_bank_header`, check magic and sizes, compute SHA-256
    over header plus image and compare with the TLV (PSA crypto or `mbedtls`)
  - apply: `boot_request_upgrade(BOOT_UPGRADE_PERMANENT)`, send the reply, `sys_reboot` after
    about 100 ms from a delayable work item
- Version marker in `main.c`: `__used const char version_marker[] = "DUMMYFW_VERSION="
  APP_VERSION_STRING;`. Check after the build that `grep -a DUMMYFW_VERSION= zephyr.signed.bin`
  finds it (no compression of the image).
- Risk: Renode's `STM32F4_FlashController` must support erase and program the way Zephyr's STM32
  flash driver does them. Check this first in step 3 with a tiny write test before writing
  `iap.c`.

### 4.6 Renode machine

The commands, run when Renode has no machine yet:

```
mach create "dummy"
machine LoadPlatformDescription @platforms/boards/stm32f4_discovery-kit.repl
emulation CreateServerSocketTerminal 3456 "con" false
connector Connect sysbus.usart3 con
emulation CreateServerSocketTerminal 3457 "api" false
connector Connect sysbus.usart2 api
emulation CreateSwitch "switch"
connector Connect sysbus.ethernet switch
emulation CreateTap "tap0" "tap"
connector Connect host.tap switch
```

`CreateTap` attaches to an existing `tap0` that the host created for the Renode user (e.g. in the
Renode container's entrypoint); then Renode itself needs no privileges. On a plain Renode (e.g. CI) the TAP isn't
needed: the smoke test can use Renode's own network server or skip REST.

Flashing (done by EmbeddedMCP's `renode` backend): `pause`, `$bin=@<path>`, load, `machine
Reset`, `start`. The backend today loads ELF only and relies on the platform script's
`macro reset` to reload `$bin`; see 6.1 for the changes step 3 needs.

### 4.7 CI

`.github/workflows/build.yml` on `ubuntu-latest`:

1. `zephyrproject-rtos/action-zephyr-setup` (pinned version) with the app path, toolchain
   `arm-zephyr-eabi` and the pinned SDK version; it runs `west init -l` and `west update`.
2. `west build -b nucleo_f429zi --sysbuild app` (step 1–2 without `--sysbuild`).
3. Renode smoke test: `antmicro/renode-test-action` (pinned Renode 1.16.1, same as the lab) with
   `renode/smoke.robot`.
4. On a `v*` tag: check tag against `app/VERSION`, rename the outputs as in SR-CI-3, write
   `SHA256SUMS`, create the release (e.g. `softprops/action-gh-release`).

Pin every action to a release tag. No secrets are needed.

## 5. Local development and testing

- Build in a container on a Linux x86_64 host, not in a small Docker VM. Either Zephyr's CI image
  (`ghcr.io/zephyrproject-rtos/ci`, large) or a Python image plus `west` and the Zephyr SDK
  minimal bundle with only `arm-zephyr-eabi`. Keep the west workspace in a Docker volume so
  `west update` runs once.
- Run in Renode: a throwaway Renode container with a TAP device, on a private network with a test
  container: `--cap-add NET_ADMIN --device /dev/net/tun`, plus a port forward to 192.0.2.1:80.
- EmbeddedMCP's Renode tests run in a `python:3.12-slim` container on the same private network,
  with the EmbeddedMCP working tree copied in and `pip install -e '.[dev]'`, then
  `pytest --run-renode` with `RENODE_HOST`, `RENODE_SHARED_DIR` (a directory both containers see
  at the same path). See `tests/integration/test_renode.py`.
- Afterwards remove containers, network, files and images you pulled only for the test.

## 6. Changes in EmbeddedMCP

### 6.1 Renode backend (step 3, possibly step 1)

- Accept `.hex` images as well as `.elf` (`sysbus LoadHEX`), since MCUboot plus application is a
  merged hex.
- Define `macro reset` at flash time to match the image format (`sysbus LoadELF $bin` or
  `sysbus LoadHEX $bin`), instead of relying on the platform script, so targets need no script of
  their own.
- Allow a target without `script`: when Renode has no machine, run `setup` alone and require a
  machine afterwards. Then the machine of 4.6 lives entirely in the target profile.

Each change gets a scenario in `tests/integration/test_renode.py`.

### 6.2 Profiles

- `profiles/benches/renode.yaml`: add `uart-api` (`socket://${RENODE_HOST}:${RENODE_API_PORT:-3457}`)
  and `dut-net` (`network_endpoint`, host `${RENODE_HOST}`, port `${RENODE_HTTP_PORT:-8080}`).
- New `profiles/targets/dummy-firmware-renode.yaml`: `api: dummy-device`; flash via `renode` with
  the setup of 4.6; console `serial_console` on `uart-con` (`eol: "\r\n"`); interfaces `rest` and
  `test_api` as in `dummy-device.yaml`; from step 3 the `update` block of `dummy-device.yaml` with
  `image_check: [ { offset: 0, hex: "3db8f396" } ]` and `image_version:
  'DUMMYFW_VERSION=([0-9A-Za-z.+-]+)'`; state `app` waits for `dummy-device ready`.

### 6.3 Tests

- `tests/integration/test_dummy_firmware.py`, marked `renode`, with pinned release URLs and
  SHA-256 like `test_renode.py`.
- **A/B against the Python simulator:** the same scenario (banner, `get_version` and `get_status`
  over test API and REST, `set_mode`, a measurement event) on `dummy-device` and on
  `dummy-firmware-renode`, with the same results. This is the evidence for stage 3 of decision
  0002 (moving the integration scenarios over and deleting the simulator), which is **not** part
  of this work.
- Step 3: update from release A to release B over REST, then `get_version` gives B; a corrupted
  image fails at verify; `prepare` in `measure` mode is refused.

### 6.4 Docs

- Decision 0002: the firmware lives in this repo, pinned by release, no submodule (replaces
  `simulators/dummy_firmware/`); record the board and the results of each step.
- `PLAN.md` M8: progress per step. `AGENTS.md` and `README.md`: the new target and test.

## 7. Work plan

Each step ends with its acceptance criteria met, committed locally (this repo) and in
EmbeddedMCP, and a short report to the maintainer. Ask before the first push and before any
deploy.

**Step 1: skeleton, UARTs only.**
Repo files (`LICENSE`, `README.md`, `AGENTS.md`, `west.yml`, `app/`, `renode/`, workflow),
`device.c`, `line_shell.c`, `console.c`, `test_api.c`; no networking yet.
Done when: the build passes in the container; in Renode the console shows
`dummy-device ready (fw 0.1.0)` and both shells answer as in FR-CON and FR-API; `smoke.robot` passes;
EmbeddedMCP's `dummy-firmware-renode` target (console and `test_api` only) passes the A/B
scenario's UART part against a locally built ELF.

**Step 2: REST over Ethernet.**
`rest.c`, network configuration, the Renode switch and TAP.
Done when: from another container, `http://renode:8080/api/version` answers; the A/B scenario
passes completely (test API and REST) against both targets.

**Step 3: update with MCUboot.**
Flash write test in Renode first (4.5 risk), then sysbuild, partitions, `iap.c`, backend changes
of 6.1, release assets of SR-CI-3.
Done when: EmbeddedMCP's `device_update` takes the device from version A to B over REST with
progress; the negative cases of 6.3 pass; tagging is rehearsed locally (the workflow's release job
can only be tried after the first push, with the maintainer's OK).

## 8. Open questions and risks

| Topic | What to do |
|---|---|
| Newest Zephyr's STM32 Ethernet driver vs. Renode's MAC model | check first in step 2 with Zephyr's echo server sample (4.2) |
| Renode's flash controller and MCUboot | write test first in step 3 (4.5) |
| HTTP server serving `/iap/status` during an upload | test early in step 3 with a slow client |
| Virtual time vs. timeouts | EmbeddedMCP's timeouts are wall-clock; if Renode runs slower, raise them in the profile, not in code |
| CI Renode without TAP | smoke test over UART only, or Renode's network server; decide in step 2 |
| Where release URLs point before the first push | local builds and file paths until the maintainer allows the push; then pin the release URLs |
