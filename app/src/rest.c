/* SPDX-License-Identifier: Apache-2.0 */
/* REST API (FR-REST): GET /api/health, /api/version, /api/status and PUT /api/mode, JSON on
 * port 80. One handler routes every request by method and path, so that unknown paths and
 * methods answer 404 with a JSON body, as the Python simulator does. Zephyr's HTTP server
 * calls it from one thread.
 */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/net/http/server.h>
#include <zephyr/net/http/service.h>
#include <zephyr/sys/util.h>

#include "app.h"
#include "device.h"

#define MODE_MAX 32

static char reply[160];
/* The body of PUT /api/mode, cut at its size. Only that path's requests collect it, and Zephyr
 * gives a resource to one client at a time.
 */
static char body[128];
static size_t body_len;
static const struct http_client_ctx *body_owner;

static void respond(struct http_response_ctx *rsp, enum http_status status, int len)
{
	rsp->status = status;
	rsp->body = (const uint8_t *)reply;
	rsp->body_len = len > 0 ? MIN((size_t)len, sizeof(reply) - 1) : 0;
	rsp->final_chunk = true;
}

/* The "mode" member of a flat JSON object; "None" when it is missing or null (as the
 * simulator's str(None)). -EINVAL when the body is not a JSON object.
 */
static int parse_mode(const char *json, char *mode)
{
	const char *p = json;
	size_t n;

	while (*p == ' ' || *p == '\r' || *p == '\n' || *p == '\t') {
		p++;
	}
	if (*p != '{' && *p != '\0') {
		return -EINVAL;
	}
	p = strstr(p, "\"mode\"");
	if (p == NULL) {
		strcpy(mode, "None");
		return 0;
	}
	p += strlen("\"mode\"");
	p += strspn(p, " \t");
	if (*p++ != ':') {
		return -EINVAL;
	}
	p += strspn(p, " \t");
	if (*p == '"') {
		p++;
		n = strcspn(p, "\"\\");
	} else {
		n = strcspn(p, " \t,}");
	}
	n = MIN(n, MODE_MAX - 1);
	memcpy(mode, p, n);
	mode[n] = '\0';
	if (strcmp(mode, "null") == 0) {
		strcpy(mode, "None");
	}
	return 0;
}

static void route(enum http_method method, const char *path, struct http_response_ctx *rsp)
{
	char mode[MODE_MAX];

	if (method == HTTP_GET && strcmp(path, "/api/health") == 0) {
		respond(rsp, HTTP_200_OK, snprintf(reply, sizeof(reply), "{\"ok\": true}"));
	} else if (method == HTTP_GET && strcmp(path, "/api/version") == 0) {
		respond(rsp, HTTP_200_OK,
			snprintf(reply, sizeof(reply), "{\"firmware\": \"%s\", \"hw_rev\": %d}",
				 dummy_fw_version(), DUMMY_HW_REV));
	} else if (method == HTTP_GET && strcmp(path, "/api/status") == 0) {
		respond(rsp, HTTP_200_OK,
			snprintf(reply, sizeof(reply),
				 "{\"mode\": \"%s\", \"uptime_s\": %u, \"temp_c\": %d, "
				 "\"hum_pct\": %d}",
				 dummy_mode_name(), dummy_uptime_ms() / 1000U, DUMMY_TEMP_C,
				 DUMMY_HUM_PCT));
	} else if (method == HTTP_PUT && strcmp(path, "/api/mode") == 0) {
		if (parse_mode(body, mode) != 0) {
			respond(rsp, HTTP_400_BAD_REQUEST,
				snprintf(reply, sizeof(reply), "{\"error\": \"invalid JSON\"}"));
		} else if (dummy_set_mode(mode) != 0) {
			respond(rsp, HTTP_400_BAD_REQUEST,
				snprintf(reply, sizeof(reply),
					 "{\"error\": \"invalid mode '%s'\"}", mode));
		} else {
			respond(rsp, HTTP_204_NO_CONTENT, 0);
		}
	} else {
		respond(rsp, HTTP_404_NOT_FOUND,
			snprintf(reply, sizeof(reply), "{\"error\": \"no such resource %.100s\"}",
				 path));
	}
}

static int handler(struct http_client_ctx *client, enum http_transaction_status status,
		   const struct http_request_ctx *req, struct http_response_ctx *rsp,
		   void *user_data)
{
	const char *path = (const char *)client->url_buffer;
	size_t n;

	ARG_UNUSED(user_data);
	if (status == HTTP_SERVER_TRANSACTION_ABORTED ||
	    status == HTTP_SERVER_TRANSACTION_COMPLETE) {
		if (body_owner == client) {
			body_owner = NULL;
		}
		return 0;
	}
	if (strcmp(path, "/api/mode") == 0) {
		if (body_owner != client) {
			body_owner = client;
			body_len = 0;
		}
		n = MIN(req->data_len, sizeof(body) - 1 - body_len);
		memcpy(&body[body_len], req->data, n);
		body_len += n;
		body[body_len] = '\0';
	}
	if (status == HTTP_SERVER_REQUEST_DATA_MORE) {
		return 0; /* answer once the whole body is in */
	}
	if (body_owner == client) {
		body_owner = NULL;
	}
	route(client->method, path, rsp);
	return 0;
}

/* One resource per path, all on the same handler: Zephyr serves a resource to one client at
 * a time (another one gets 409), so each path gets its own. Every method reaches the handler,
 * which answers 404 for a method a path doesn't take, as the simulator does.
 */
#define API_DETAIL                                                                          \
	{                                                                                   \
		.common = {                                                                 \
			.type = HTTP_RESOURCE_TYPE_DYNAMIC,                                 \
			.bitmask_of_supported_http_methods =                               \
				BIT(HTTP_GET) | BIT(HTTP_PUT) | BIT(HTTP_POST),             \
			.content_type = "application/json",                                 \
		},                                                                          \
		.cb = handler,                                                              \
	}

#define API_RESOURCE(name, path)                                                            \
	static struct http_resource_detail_dynamic name##_detail = API_DETAIL;              \
	HTTP_RESOURCE_DEFINE(name##_resource, dummy_http, path, &name##_detail)

static struct http_resource_detail_dynamic fallback_detail = API_DETAIL;
static uint16_t http_port = 80;

HTTP_SERVICE_DEFINE(dummy_http, NULL, &http_port, CONFIG_HTTP_SERVER_MAX_CLIENTS, 4, NULL,
		    &fallback_detail.common, NULL);

API_RESOURCE(health, "/api/health");
API_RESOURCE(version, "/api/version");
API_RESOURCE(status, "/api/status");
API_RESOURCE(mode, "/api/mode");

int rest_start(void)
{
	return http_server_start();
}
