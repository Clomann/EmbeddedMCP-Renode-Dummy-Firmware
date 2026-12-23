# AGENTS.md

Zephyr firmware that implements EmbeddedMCP's dummy device contract in Renode. Read
[doc/design.md](doc/design.md) first; the requirements are in [doc/req/](doc/req/). Where they
and EmbeddedMCP's Python simulator (`src/embedmcp/simulators/dummy_device/`) disagree, the
simulator wins.

## Commands

Build and test on Linux x86_64 in containers (not on a small Mac Docker VM):

```sh
docker build -t dummyfw-build docker
docker run --rm -v dummyfw-ws:/ws -v "$PWD":/ws/dummy-firmware dummyfw-build sh -c '
  cd /ws && (test -d .west || west init -l dummy-firmware) && west update &&
  west build -b nucleo_f429zi --sysbuild -d dummy-firmware/build dummy-firmware/app'
docker run --rm -u root --cap-add NET_ADMIN --device /dev/net/tun -v "$PWD:/w" -w /w \
  antmicro/renode:1.16.1 renode/smoke-with-tap.sh --results-dir /tmp/res \
  --variable HEX:/w/build/merged_nucleo_f429zi_stm32f429xx.hex \
  --variable UPDATE:/w/build/app/zephyr/zephyr.signed.bin
```

The smoke test must pass before every commit that changes `app/` or `renode/`.

## Rules

- Keep it small (about 500–700 lines of C) and as simple as the Python simulator. One module
  per interface; only `app/src/device.c` holds state.
- No fault injection or test knobs in the firmware.
- `app/VERSION` is the only source of the version.
- Pin everything: Zephyr and modules in `west.yml`, the SDK in `docker/Dockerfile` and the
  workflow, every GitHub Action to a release tag.
- Nothing describes a real product.
- Commits: agents may commit locally once the smoke test passes. Conventional Commits
  (`feat`, `fix`, `build`, `ci`, `docs`, `chore`, `test`, `refactor`), the smallest coherent
  change each, no attribution lines. Don't push without the maintainer's OK.
