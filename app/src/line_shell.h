/* SPDX-License-Identifier: Apache-2.0 */
/* A line shell on a UART, shared by the console and the test API. No echo. A line ends at
 * '\r' or '\n'; an empty line counts only when it ends at '\r', so "\r\n" is one line.
 * Each write goes out in one piece, so lines from different threads never interleave.
 */
#ifndef DUMMY_LINE_SHELL_H_
#define DUMMY_LINE_SHELL_H_

#include <stddef.h>
#include <stdint.h>

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/ring_buffer.h>

#define LINE_SHELL_PROMPT "> "
#define LINE_SHELL_LINE_MAX 128

struct line_shell;

/* Called from the system work queue with one input line (without its line end). */
typedef void (*line_shell_handler_t)(struct line_shell *sh, char *line);

struct line_shell {
	const struct device *uart;
	line_shell_handler_t handle;
	struct ring_buf rx;
	uint8_t rx_buf[256];
	struct k_work work;
	struct k_mutex lock;
	char line[LINE_SHELL_LINE_MAX];
	size_t len;
};

int line_shell_start(struct line_shell *sh, const struct device *uart,
		     line_shell_handler_t handle);
void line_shell_write(struct line_shell *sh, const char *text);
void line_shell_printf(struct line_shell *sh, const char *fmt, ...);

/* Returns the next whitespace-separated word of *rest (NUL-terminated in place) and
 * advances *rest past it; NULL when no word is left.
 */
char *line_shell_word(char **rest);

#endif
