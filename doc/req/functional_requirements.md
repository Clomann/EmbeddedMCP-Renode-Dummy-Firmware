# Functional requirements

What the dummy firmware does, as seen from outside: its UARTs, its REST API and its update. How
it is built and released is in [software_requirements.md](software_requirements.md); the design
is in [../design.md](../design.md).

## Scope

The firmware stands in for a device in EmbeddedMCP's own regression tests. It implements the same
contract as EmbeddedMCP's Python dummy device simulator, so the same test scenarios run against
both. The contract is defined by, in the EmbeddedMCP repo:

- `profiles/apis/dummy-device.yaml` (operations and their bindings)
- `profiles/targets/dummy-device.yaml` (console, interfaces, update steps)
- `src/embedmcp/simulators/dummy_device/`: `device.py`, `console.py`, `text_shell.py`,
  `rest_server.py`, `iap.py`

Where this document and the simulator disagree, the simulator wins.

## Device model

| ID | Requirement |
|---|---|
| FR-DEV-1 | The hardware revision is `1`. |
| FR-DEV-2 | The firmware version is a semantic version `X.Y.Z` (source: SR-BLD-3). |
| FR-DEV-3 | The device has the modes `idle`, `measure` and `sleep`. It is in `idle` after every boot. |
| FR-DEV-4 | The sensor values are constant: `temp_c = 21`, `hum_pct = 40`, so tests can compare interfaces. |
| FR-DEV-5 | Uptime is counted in whole seconds since the application started. |
| FR-DEV-6 | While the application doesn't run (booting, halted, in the bootloader), neither UART answers and no HTTP request is answered. |
| FR-DEV-7 | The firmware has no fault injection of its own. Faults come from outside (Renode pauses the CPU, cuts the network, corrupts flash). |

## Console UART

115200 8N1. Lines end with `\r\n`. The prompt is `"> "`.

| ID | Requirement |
|---|---|
| FR-CON-1 | Boot output ends with exactly `dummy-device ready (fw X.Y.Z)`, then the prompt. Lines before it are free (Zephyr's boot banner, MCUboot, `[app] starting dummy-device fw X.Y.Z`). |
| FR-CON-2 | While running, the console answers the commands in the table below. |
| FR-CON-3 | An unknown command answers `ERR 1 unknown command '<cmd>'`. |
| FR-CON-4 | An empty line answers with the prompt alone. |
| FR-CON-5 | Every reply ends with `\r\n> `. |
| FR-CON-6 | Log output may appear on the console but never inside a line of a reply. |

| Command | Reply |
|---|---|
| `help` | `commands: help, version, status, reboot` |
| `version` | `fw=X.Y.Z hw=1` |
| `status` | `state=running uptime=<s.s> boots=<n>` (`boots` may stay `1`: the firmware has no persistent storage to count resets) |
| `reboot` | `rebooting`, then a warm reboot |

## Test API UART

A second UART, 115200 8N1, no echo, prompt `"> "`.

| ID | Requirement |
|---|---|
| FR-API-1 | The test API answers the commands in the table below while running. |
| FR-API-2 | Every reply ends with `\r\n> `. |
| FR-API-3 | It does not echo input. |
| FR-API-4 | In `measure` mode it sends `EVT meas t=21 h=40\r\n` on its own every 0.2 s (virtual time). |
| FR-API-5 | An event line never splits a reply line. |

| Command | Reply |
|---|---|
| `version` | `fw=X.Y.Z hw=1` |
| `status` | `mode=<mode> uptime_s=<n> temp_c=21 hum_pct=40` (in this key order) |
| `mode <idle\|measure\|sleep>` | `OK` |
| `mode <other>` or `mode` alone | `ERR 2 invalid mode '<arg>'` |
| any other command | `ERR 1 unknown command '<cmd>'` |
| empty line | the prompt alone |

## REST API

| ID | Requirement |
|---|---|
| FR-REST-1 | HTTP/1.1 on port 80 at the static address `192.0.2.1/24`, gateway `192.0.2.2`. |
| FR-REST-2 | Bodies are JSON with `Content-Type: application/json`. |
| FR-REST-3 | The device answers the requests in the table below. |
| FR-REST-4 | It serves at least 3 clients at once (EmbeddedMCP polls `/iap/status` during an upload). |

| Request | Answer |
|---|---|
| `GET /api/health` | 200 `{"ok": true}` |
| `GET /api/version` | 200 `{"firmware": "X.Y.Z", "hw_rev": 1}` |
| `GET /api/status` | 200 `{"mode": "idle", "uptime_s": 12, "temp_c": 21, "hum_pct": 40}` |
| `PUT /api/mode` with `{"mode": "measure"}` | 204 without body; invalid mode: 400 `{"error": "..."}` |
| anything else | 404 `{"error": "no such resource <path>"}` |

## Update (IAP over REST)

Same endpoints, fields and reasons as the simulator's `iap.py`. Only the image format differs: an
MCUboot image (SR-IMG-2) instead of the simulator's `DUMMYFW` format.

| ID | Requirement |
|---|---|
| FR-IAP-1 | The device answers the update requests in the table below. |
| FR-IAP-2 | `prepare` and `apply` are refused in `measure` mode with reason `logger_running`. |
| FR-IAP-3 | `upload_received` counts bytes written to flash, and `/iap/status` answers while an upload runs. |
| FR-IAP-4 | A connection that drops mid-upload gives `upload_state=error`, `error_reason=incomplete`. |
| FR-IAP-5 | After the upload the image is verified: MCUboot header magic, sizes consistent with what arrived, SHA-256 TLV matches. A failure gives `verify_state=error`, `error_reason=verify`. |
| FR-IAP-6 | `apply` without a verified image is refused with reason `image_not_verified`. |
| FR-IAP-7 | After a successful `apply` the old firmware still sends its reply, then goes down; MCUboot installs the image, and the new version answers `GET /api/version`. |

| Request | Answer |
|---|---|
| `GET /iap/prepare` | `{"ok": true, "reason": "slot_erased"}` after erasing the update slot, or a refusal |
| `POST /iap/upload` (body: the signed image, `Content-Length` set) | streams into the update slot; 200 `{"ok": true}` once the whole body arrived |
| `GET /iap/status` | `{"logger_active", "upload_state", "upload_received", "upload_total", "verify_state", "verified", "apply_ready", "error_reason"}` |
| `GET /iap/apply` | `{"ok": true, "reason": "reboot_requested"}`, then a reboot into the new image, or a refusal |

Status values: `upload_state` is `idle | in_progress | ready | error`; `verify_state` is
`idle | verified | error`; `error_reason` is `none | incomplete | verify`.

## Not required

| ID | Not part of this firmware |
|---|---|
| FR-NO-1 | PWM output for the logic analyzer scenarios: Renode can't feed a logic analyzer; the Python simulator keeps covering those. |
| FR-NO-2 | CAN, persistent settings, real sensors. |
| FR-NO-3 | Security beyond MCUboot's default image signature. |
