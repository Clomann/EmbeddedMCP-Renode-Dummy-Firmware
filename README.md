# EmbeddedMCP Renode dummy firmware

A small Zephyr application that stands in for a device in EmbeddedMCP's regression tests
(EmbeddedMCP: a generic automation layer for embedded integration tests). It implements the
same contract as EmbeddedMCP's Python dummy device simulator, so the same scenarios run against
real firmware in [Renode](https://renode.io): flash and reset through Renode's monitor, a
console and a text-command test API over UARTs, and (from later steps) REST over simulated
Ethernet and an update with MCUboot.

It doesn't resemble any product, and it has no fault knobs: faults come from outside (Renode
pauses the CPU, cuts the network, corrupts flash).

- Requirements: [doc/req/functional_requirements.md](doc/req/functional_requirements.md),
  [doc/req/software_requirements.md](doc/req/software_requirements.md)
- Design and work plan: [doc/design.md](doc/design.md)

## Status

| Step | Content | State |
|---|---|---|
| 1 | Console (`usart3`) and test API (`usart2`) | done |
| 2 | REST over Ethernet | planned |
| 3 | Update over REST with MCUboot | planned |

## Interfaces

| Interface | Where | Contract |
|---|---|---|
| Console | `usart3`, 115200 8N1; Renode socket terminal TCP 3457 | `help`, `version`, `status`, `reboot`; banner `dummy-device ready (fw X.Y.Z)` |
| Test API | `usart2`, 115200 8N1; Renode socket terminal TCP 3458 | `version`, `status`, `mode <idle\|measure\|sleep>`; `EVT meas t=21 h=40` every 0.2 s in `measure` |

Platform: Zephyr v4.5.1, board `nucleo_f429zi`, Renode 1.16.1 with
`@platforms/boards/stm32f4_discovery-kit.repl`. The version comes from
[app/VERSION](app/VERSION) only.

## Build

The build runs in a container on Linux x86_64 (the image has west, Zephyr's Python
requirements and the Zephyr SDK 1.0.1 with `arm-zephyr-eabi`). The west workspace lives in a
Docker volume, so `west update` fetches once:

```sh
docker build -t dummyfw-build docker
docker run --rm -v dummyfw-ws:/ws -v "$PWD":/ws/dummy-firmware dummyfw-build sh -c '
  cd /ws && (test -d .west || west init -l dummy-firmware) && west update &&
  west build -b nucleo_f429zi -d dummy-firmware/build dummy-firmware/app'
```

The image is `build/zephyr/zephyr.elf`.

## Run in Renode

```sh
renode --disable-xwt -e '$bin=@build/zephyr/zephyr.elf; include @renode/dummy.resc; start'
nc localhost 3457    # console
nc localhost 3458    # test API
```

Smoke test (Renode's Robot Framework):

```sh
docker run --rm -v "$PWD:/w" -w /w antmicro/renode:1.16.1 \
  renode-test renode/smoke.robot --results-dir /tmp/res --variable ELF:/w/build/zephyr/zephyr.elf
```

## Release

CI ([.github/workflows/build.yml](.github/workflows/build.yml)) builds every push and runs the
smoke test. A tag `vX.Y.Z` that matches `app/VERSION` publishes a GitHub release with
`dummy-firmware-X.Y.Z.elf` and `SHA256SUMS`. EmbeddedMCP pins a release by URL and SHA-256.

## License

[Apache-2.0](LICENSE), as Zephyr.
