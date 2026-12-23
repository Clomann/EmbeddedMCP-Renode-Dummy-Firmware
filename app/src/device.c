/* SPDX-License-Identifier: Apache-2.0 */
#include "device.h"

#include <errno.h>
#include <string.h>

#include <zephyr/app_version.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>

static const char *const mode_names[] = {
	[DUMMY_MODE_IDLE] = "idle",
	[DUMMY_MODE_MEASURE] = "measure",
	[DUMMY_MODE_SLEEP] = "sleep",
};

static atomic_t mode;
static int64_t started_ms;

void dummy_init(void)
{
	atomic_set(&mode, DUMMY_MODE_IDLE);
	started_ms = k_uptime_get();
}

const char *dummy_fw_version(void)
{
	return APP_VERSION_STRING;
}

enum dummy_mode dummy_mode(void)
{
	return (enum dummy_mode)atomic_get(&mode);
}

const char *dummy_mode_name(void)
{
	return mode_names[dummy_mode()];
}

int dummy_set_mode(const char *name)
{
	for (size_t i = 0; i < ARRAY_SIZE(mode_names); i++) {
		if (strcmp(name, mode_names[i]) == 0) {
			atomic_set(&mode, (atomic_val_t)i);
			return 0;
		}
	}
	return -EINVAL;
}

uint32_t dummy_uptime_ms(void)
{
	return (uint32_t)(k_uptime_get() - started_ms);
}

int dummy_boots(void)
{
	return 1;
}
