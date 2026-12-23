/* SPDX-License-Identifier: Apache-2.0 */
#include "line_shell.h"

#include <errno.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>

#include <zephyr/drivers/uart.h>

static void uart_isr(const struct device *dev, void *user_data)
{
	struct line_shell *sh = user_data;
	uint8_t buf[16];
	int n;

	uart_irq_update(dev);
	if (!uart_irq_rx_ready(dev)) {
		return;
	}
	while ((n = uart_fifo_read(dev, buf, sizeof(buf))) > 0) {
		ring_buf_put(&sh->rx, buf, n); /* drops input on overflow */
	}
	k_work_submit(&sh->work);
}

static void rx_work(struct k_work *work)
{
	struct line_shell *sh = CONTAINER_OF(work, struct line_shell, work);
	uint8_t c;

	while (ring_buf_get(&sh->rx, &c, 1) == 1) {
		if (c == '\r' || c == '\n') {
			bool dispatch = sh->len > 0 || c == '\r';

			sh->line[sh->len] = '\0';
			sh->len = 0;
			if (dispatch) {
				sh->handle(sh, sh->line);
			}
		} else if (sh->len < sizeof(sh->line) - 1) {
			sh->line[sh->len++] = (char)c; /* a longer line is cut */
		}
	}
}

int line_shell_start(struct line_shell *sh, const struct device *uart,
		     line_shell_handler_t handle)
{
	int err;

	if (!device_is_ready(uart)) {
		return -ENODEV;
	}
	sh->uart = uart;
	sh->handle = handle;
	sh->len = 0;
	ring_buf_init(&sh->rx, sizeof(sh->rx_buf), sh->rx_buf);
	k_work_init(&sh->work, rx_work);
	k_mutex_init(&sh->lock);

	err = uart_irq_callback_user_data_set(uart, uart_isr, sh);
	if (err) {
		return err;
	}
	uart_irq_rx_enable(uart);
	return 0;
}

void line_shell_write(struct line_shell *sh, const char *text)
{
	k_mutex_lock(&sh->lock, K_FOREVER);
	for (const char *p = text; *p != '\0'; p++) {
		uart_poll_out(sh->uart, *p);
	}
	k_mutex_unlock(&sh->lock);
}

void line_shell_printf(struct line_shell *sh, const char *fmt, ...)
{
	char buf[LINE_SHELL_LINE_MAX + 64];
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(buf, sizeof(buf), fmt, ap);
	va_end(ap);
	line_shell_write(sh, buf);
}

char *line_shell_word(char **rest)
{
	char *p = *rest;
	char *word;

	while (*p == ' ' || *p == '\t') {
		p++;
	}
	if (*p == '\0') {
		*rest = p;
		return NULL;
	}
	word = p;
	while (*p != '\0' && *p != ' ' && *p != '\t') {
		p++;
	}
	if (*p != '\0') {
		*p++ = '\0';
	}
	*rest = p;
	return word;
}
