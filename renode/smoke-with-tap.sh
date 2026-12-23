#!/bin/sh
# Run smoke.robot with Ethernet: give Renode a TAP device tap0 with the host side of the
# firmware's subnet (192.0.2.2/24), then run every test, the REST ones (tag tap) included.
# Run as root in the antmicro/renode image with --cap-add NET_ADMIN --device /dev/net/tun:
#
#   docker run --rm -u root --cap-add NET_ADMIN --device /dev/net/tun -v "$PWD:/w" -w /w \
#     antmicro/renode:1.16.1 renode/smoke-with-tap.sh --results-dir /tmp/res \
#     --variable ELF:/w/build/zephyr/zephyr.elf
set -eu
apt-get update -qq
# The Renode image is Ubuntu jammy; its release pocket keeps this version for good.
apt-get install -y -qq --no-install-recommends iproute2=5.15.0-1ubuntu2 >/dev/null
ip tuntap add dev tap0 mode tap
ip addr add 192.0.2.2/24 dev tap0
ip link set tap0 up
exec renode-test "$(dirname "$0")/smoke.robot" "$@"
