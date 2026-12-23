# EmbeddedMCP Renode dummy firmware

A small Zephyr application that stands in for a device in EmbeddedMCP's regression tests
(EmbeddedMCP: a generic automation layer for embedded integration tests). It implements the
same contract as EmbeddedMCP's Python dummy device simulator, so the same scenarios run against
real firmware in [Renode](https://renode.io): flash and reset through Renode's monitor, a
console and a text-command test API over UARTs, REST over simulated Ethernet and an update over
REST with MCUboot.

It doesn't resemble any product, and it has no fault knobs: faults come from outside (Renode
pauses the CPU, cuts the network, corrupts flash).

- Requirements: [doc/req/functional_requirements.md](doc/req/functional_requirements.md),
  [doc/req/software_requirements.md](doc/req/software_requirements.md)
- Design and work plan: [doc/design.md](doc/design.md)

## Status

| Step | Content | State |
|---|---|---|
| 1 | Console (`usart3`) and test API (`usart2`) | done |
| 2 | REST over Ethernet | done |
| 3 | Update over REST with MCUboot | done |

## Interfaces

| Interface | Where | Contract |
|---|---|---|
| Console | `usart3`, 115200 8N1; Renode socket terminal TCP 3457 | `help`, `version`, `status`, `reboot`; banner `dummy-device ready (fw X.Y.Z)` |
| Test API | `usart2`, 115200 8N1; Renode socket terminal TCP 3458 | `version`, `status`, `mode <idle\|measure\|sleep>`; `EVT meas t=21 h=40` every 0.2 s in `measure` |
| REST | Ethernet, `192.0.2.1/24` (gateway `192.0.2.2`), HTTP port 80 | `GET /api/health`, `/api/version`, `/api/status`; `PUT /api/mode` |
| Update | REST, as above | `GET /iap/prepare`, `POST /iap/upload` (MCUboot's signed image), `GET /iap/status`, `GET /iap/apply` |

Platform: Zephyr v4.5.1, board `nucleo_f429zi`, Renode 1.16.1 with
`@platforms/boards/stm32f4_discovery-kit.repl`. The version comes from
[app/VERSION](app/VERSION) only.

## Build

The build runs in a container on Linux x86_64 (the image has west, Zephyr's and imgtool's Python
requirements and the Zephyr SDK 1.0.1 with `arm-zephyr-eabi`). The west workspace lives in a
Docker volume, so `west update` fetches once:

```sh
docker build -t dummyfw-build docker
docker run --rm -v dummyfw-ws:/ws -v "$PWD":/ws/dummy-firmware dummyfw-build sh -c '
  cd /ws && (test -d .west || west init -l dummy-firmware) && west update &&
  west build -b nucleo_f429zi --sysbuild -d dummy-firmware/build dummy-firmware/app'
```

Sysbuild builds MCUboot (overwrite-only upgrades, its default signing key) and the application:

| File in `build/` | What |
|---|---|
| `merged_nucleo_f429zi_stm32f429xx.hex` | the flash image: MCUboot and the signed application |
| `app/zephyr/zephyr.signed.bin` | the update image, for `POST /iap/upload` |
| `app/zephyr/zephyr.elf` | the application, for symbols |

Flash layout: MCUboot 128 KB at `0x08000000`, slot 0 and slot 1 of 256 KB each at `0x08020000`
and `0x08060000` (the board's partitions, with MCUboot's grown for its RSA code).

## Run in Renode

```sh
renode --disable-xwt -e 'include @renode/dummy.resc; sysbus LoadHEX @build/merged_nucleo_f429zi_stm32f429xx.hex; start'
nc localhost 3457    # console
nc localhost 3458    # test API
```

For REST, include `renode/tap.resc` before `start`. It connects the MAC to the host's TAP
device `tap0`, which must exist with the address `192.0.2.2/24` (Linux only; owned by Renode's
user, or Renode runs as root). Then `curl http://192.0.2.1/api/version`.

`renode/dummy.resc` maps the flash at `0x0` as well, as the board booting from flash does, so
every reset starts MCUboot; a reset loads nothing, and what was written to the flash stays. It
also works around a bug in Renode's Ethernet MAC model: it raises its interrupt while no DMA
interrupt is enabled, and Zephyr's driver then hangs in its ISR.

Smoke test (Renode's Robot Framework), with REST through a TAP device in the container:

```sh
docker run --rm -u root --cap-add NET_ADMIN --device /dev/net/tun -v "$PWD:/w" -w /w \
  antmicro/renode:1.16.1 renode/smoke-with-tap.sh --results-dir /tmp/res \
  --variable HEX:/w/build/merged_nucleo_f429zi_stm32f429xx.hex \
  --variable UPDATE:/w/build/app/zephyr/zephyr.signed.bin
```

The update test installs the build's own signed image (the version stays); it takes about 20 s.
Without a TAP device: `renode-test renode/smoke.robot --exclude tap ...` in the same image.

## Release

CI ([.github/workflows/build.yml](.github/workflows/build.yml)) builds every push and runs the
smoke test. A tag `vX.Y.Z` that matches `app/VERSION` publishes a GitHub release with
`dummy-firmware-X.Y.Z.hex` (flash image), `dummy-firmware-X.Y.Z.signed.bin` (update image),
`dummy-firmware-X.Y.Z.elf` (application), the Renode machine `dummy-firmware-X.Y.Z.resc` (a copy
of `renode/dummy.resc`) and `SHA256SUMS`. EmbeddedMCP pins a release by URL and SHA-256.

## License

[Apache-2.0](LICENSE), as Zephyr.
