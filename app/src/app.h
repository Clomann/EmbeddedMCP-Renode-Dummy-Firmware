/* SPDX-License-Identifier: Apache-2.0 */
/* Entry points of the interface modules, called from main(). */
#ifndef DUMMY_APP_H_
#define DUMMY_APP_H_

/* Console UART (FR-CON). */
int console_start(void);
void console_write(const char *text);

/* Test API UART (FR-API). */
int test_api_start(void);

/* REST API over Ethernet (FR-REST). */
int rest_start(void);

#endif
