/* SPDX-License-Identifier: Apache-2.0 */
/* Start-up: the device model, then the interfaces, then the banner (FR-CON-1). */
#include <stdio.h>

#include <zephyr/app_version.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "app.h"
#include "device.h"
#include "line_shell.h"

LOG_MODULE_REGISTER(app, LOG_LEVEL_INF);

#define MARKER_KEY "DUMMYFW_VERSION="

/* EmbeddedMCP reads the version of an image file from this marker (SR-IMG-3). */
__used const char version_marker[] = MARKER_KEY APP_VERSION_STRING;

int main(void)
{
	const char *version = &version_marker[sizeof(MARKER_KEY) - 1];
	char line[64];
	int err;

	dummy_init();
	err = console_start();
	if (err) {
		LOG_ERR("console: %d", err);
		return 0;
	}
	snprintf(line, sizeof(line), "[app] starting dummy-device fw %s\r\n", version);
	console_write(line);

	err = test_api_start();
	if (err) {
		LOG_ERR("test api: %d", err);
	}
	err = rest_start();
	if (err) {
		LOG_ERR("rest: %d", err);
	}

	snprintf(line, sizeof(line), "dummy-device ready (fw %s)\r\n" LINE_SHELL_PROMPT, version);
	console_write(line);
	return 0;
}
