/* SPDX-License-Identifier: Apache-2.0 */
/* Console commands (FR-CON): help, version, status, reboot. */
#include <string.h>

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/reboot.h>

#include "app.h"
#include "device.h"
#include "line_shell.h"

#define EOL_PROMPT "\r\n" LINE_SHELL_PROMPT

static struct line_shell console;

static void handle(struct line_shell *sh, char *line)
{
	char *rest = line;
	const char *cmd = line_shell_word(&rest);
	uint32_t ms = dummy_uptime_ms();

	if (cmd == NULL) {
		line_shell_write(sh, LINE_SHELL_PROMPT);
	} else if (strcmp(cmd, "help") == 0) {
		line_shell_write(sh, "commands: help, version, status, reboot" EOL_PROMPT);
	} else if (strcmp(cmd, "version") == 0) {
		line_shell_printf(sh, "fw=%s hw=%d" EOL_PROMPT, dummy_fw_version(), DUMMY_HW_REV);
	} else if (strcmp(cmd, "status") == 0) {
		line_shell_printf(sh, "state=running uptime=%u.%u boots=%d" EOL_PROMPT,
				  ms / 1000U, (ms % 1000U) / 100U, dummy_boots());
	} else if (strcmp(cmd, "reboot") == 0) {
		line_shell_write(sh, "rebooting\r\n");
		k_sleep(K_MSEC(10)); /* let the last character leave the UART */
		sys_reboot(SYS_REBOOT_WARM);
	} else {
		line_shell_printf(sh, "ERR 1 unknown command '%s'" EOL_PROMPT, cmd);
	}
}

int console_start(void)
{
	return line_shell_start(&console, DEVICE_DT_GET(DT_CHOSEN(zephyr_console)), handle);
}

void console_write(const char *text)
{
	line_shell_write(&console, text);
}
