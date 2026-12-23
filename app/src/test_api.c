/* SPDX-License-Identifier: Apache-2.0 */
/* Test API commands and events (FR-API): version, status, mode; "EVT meas" every 0.2 s in
 * measure mode.
 */
#include <string.h>

#include <zephyr/device.h>
#include <zephyr/kernel.h>

#include "app.h"
#include "device.h"
#include "line_shell.h"

#define EOL_PROMPT "\r\n" LINE_SHELL_PROMPT
#define EVENT_PERIOD K_MSEC(200)

static struct line_shell api;

static void handle(struct line_shell *sh, char *line)
{
	char *rest = line;
	const char *cmd = line_shell_word(&rest);

	if (cmd == NULL) {
		line_shell_write(sh, LINE_SHELL_PROMPT);
	} else if (strcmp(cmd, "version") == 0) {
		line_shell_printf(sh, "fw=%s hw=%d" EOL_PROMPT, dummy_fw_version(), DUMMY_HW_REV);
	} else if (strcmp(cmd, "status") == 0) {
		line_shell_printf(sh, "mode=%s uptime_s=%u temp_c=%d hum_pct=%d" EOL_PROMPT,
				  dummy_mode_name(), dummy_uptime_ms() / 1000U, DUMMY_TEMP_C,
				  DUMMY_HUM_PCT);
	} else if (strcmp(cmd, "mode") == 0) {
		const char *arg = line_shell_word(&rest);

		if (arg != NULL && dummy_set_mode(arg) == 0) {
			line_shell_write(sh, "OK" EOL_PROMPT);
		} else {
			line_shell_printf(sh, "ERR 2 invalid mode '%s'" EOL_PROMPT,
					  arg != NULL ? arg : "");
		}
	} else {
		line_shell_printf(sh, "ERR 1 unknown command '%s'" EOL_PROMPT, cmd);
	}
}

static void event_work_handler(struct k_work *work)
{
	ARG_UNUSED(work);
	if (dummy_mode() == DUMMY_MODE_MEASURE) {
		line_shell_printf(&api, "EVT meas t=%d h=%d\r\n", DUMMY_TEMP_C, DUMMY_HUM_PCT);
	}
}

static K_WORK_DEFINE(event_work, event_work_handler);

static void event_tick(struct k_timer *timer)
{
	ARG_UNUSED(timer);
	k_work_submit(&event_work);
}

static K_TIMER_DEFINE(event_timer, event_tick, NULL);

int test_api_start(void)
{
	int err = line_shell_start(&api, DEVICE_DT_GET(DT_CHOSEN(dummy_test_api)), handle);

	if (err == 0) {
		k_timer_start(&event_timer, EVENT_PERIOD, EVENT_PERIOD);
	}
	return err;
}
