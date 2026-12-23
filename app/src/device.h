/* SPDX-License-Identifier: Apache-2.0 */
/* The device model (FR-DEV): the only module that holds state. Every interface reads and
 * changes the device through these functions.
 */
#ifndef DUMMY_DEVICE_H_
#define DUMMY_DEVICE_H_

#include <stdint.h>

#define DUMMY_HW_REV  1
#define DUMMY_TEMP_C  21 /* constant, so tests can compare interfaces */
#define DUMMY_HUM_PCT 40

enum dummy_mode {
	DUMMY_MODE_IDLE,
	DUMMY_MODE_MEASURE,
	DUMMY_MODE_SLEEP,
};

/* Called once at start-up: mode idle, uptime counts from here. */
void dummy_init(void);

const char *dummy_fw_version(void);
enum dummy_mode dummy_mode(void);
const char *dummy_mode_name(void);

/* Sets the mode by name; -EINVAL for anything but idle, measure and sleep. */
int dummy_set_mode(const char *name);

/* Milliseconds since dummy_init(). */
uint32_t dummy_uptime_ms(void);

/* Boots since power-on. Always 1: there is no persistent storage to count resets. */
int dummy_boots(void);

#endif
