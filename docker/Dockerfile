# Build environment: west, Zephyr's and imgtool's Python requirements and the Zephyr SDK with
# only the arm-zephyr-eabi toolchain (SR-PLAT-2, SR-BLD-4). Linux x86_64.
#
#   docker build -t dummyfw-build docker
#   docker run --rm -v dummyfw-ws:/ws -v "$PWD":/ws/dummy-firmware dummyfw-build \
#     sh -c 'cd /ws && (test -d .west || west init -l dummy-firmware) && west update &&
#            west build -b nucleo_f429zi -d dummy-firmware/build dummy-firmware/app'
FROM python:3.12-slim-bookworm

ARG ZEPHYR_VERSION=v4.5.1
ARG SDK_VERSION=1.0.1
# MCUboot's revision in Zephyr's west.yml at ZEPHYR_VERSION: imgtool signs the update image.
ARG MCUBOOT_REVISION=d7a6b3d9f4e3c3781c27bf7b6c401fff9c6d4b46

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
       ca-certificates curl file git make ninja-build wget xz-utils \
    && rm -rf /var/lib/apt/lists/*

# CMake from PyPI: Zephyr needs >= 3.28, Debian bookworm has 3.25.
RUN pip install --no-cache-dir west==1.5.0 cmake==3.31.10 \
    && curl -fsSL "https://raw.githubusercontent.com/zephyrproject-rtos/zephyr/${ZEPHYR_VERSION}/scripts/requirements-base.txt" \
       -o /tmp/requirements-base.txt \
    && curl -fsSL "https://raw.githubusercontent.com/zephyrproject-rtos/mcuboot/${MCUBOOT_REVISION}/scripts/requirements.txt" \
       -o /tmp/requirements-imgtool.txt \
    && pip install --no-cache-dir -r /tmp/requirements-base.txt -r /tmp/requirements-imgtool.txt \
    && rm /tmp/requirements-base.txt /tmp/requirements-imgtool.txt

RUN curl -fsSL "https://github.com/zephyrproject-rtos/sdk-ng/releases/download/v${SDK_VERSION}/zephyr-sdk-${SDK_VERSION}_linux-x86_64_minimal.tar.xz" \
       | tar -xJ -C /opt \
    && /opt/zephyr-sdk-${SDK_VERSION}/setup.sh -t arm-zephyr-eabi -c

# The repo is mounted with another owner than root.
RUN git config --global --add safe.directory '*'

WORKDIR /ws
