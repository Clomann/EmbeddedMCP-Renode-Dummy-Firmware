# SPDX-License-Identifier: Apache-2.0
cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(dummy_firmware)

target_sources(app PRIVATE
  src/main.c
  src/device.c
  src/line_shell.c
  src/console.c
  src/test_api.c
  src/rest.c
  src/iap.c
)

# The REST API's static HTTP resources.
zephyr_linker_sources(SECTIONS sections-rom.ld)
zephyr_linker_section(NAME http_resource_desc_dummy_http
  KVMA RAM_REGION GROUP RODATA_REGION)
