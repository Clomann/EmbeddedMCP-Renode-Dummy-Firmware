/* SPDX-License-Identifier: Apache-2.0 */
/* Update over REST (FR-IAP): GET /iap/prepare, POST /iap/upload, GET /iap/status and
 * GET /iap/apply, with the fields and reasons of the Python simulator's iap.py. The image is
 * MCUboot's signed binary: it streams into the secondary slot, is checked once it is in
 * (magic, sizes, SHA-256 TLV), and apply marks it for MCUboot's overwrite-only upgrade and
 * reboots. As in the simulator, the update's progress is this module's own.
 */
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include <zephyr/dfu/flash_img.h>
#include <zephyr/dfu/mcuboot.h>
#include <zephyr/kernel.h>
#include <zephyr/net/http/server.h>
#include <zephyr/net/http/service.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/reboot.h>

#include "device.h"

#define SLOT PARTITION_ID(slot1_partition)

/* MCUboot's image format (bootutil/image.h): a 32-byte header, the image, protected TLVs,
 * then TLVs that hold the SHA-256 of everything before the protected TLVs' end.
 */
#define IMAGE_MAGIC         0x96f3b83dU
#define TLV_INFO_MAGIC      0x6907U
#define TLV_PROT_INFO_MAGIC 0x6908U
#define TLV_SHA256          0x10U

static const char *const upload_names[] = {"idle", "in_progress", "ready", "error"};
enum { UPLOAD_IDLE, UPLOAD_IN_PROGRESS, UPLOAD_READY, UPLOAD_ERROR };

static struct {
	int upload;
	bool verified;
	bool verify_failed;
	const char *error_reason; /* none | incomplete | verify */
	size_t received;          /* bytes in flash */
	size_t total;
} st = {.error_reason = "none"};

static struct flash_img_context img;
static const struct http_client_ctx *uploader;
static int write_err;
static char reply[256];

static void clear(void)
{
	memset(&st, 0, sizeof(st));
	st.error_reason = "none";
}

static int read_le16(const struct flash_area *fa, size_t off, uint16_t out[2])
{
	uint8_t b[4];
	int rc = flash_area_read(fa, off, b, sizeof(b));

	out[0] = sys_get_le16(&b[0]);
	out[1] = sys_get_le16(&b[2]);
	return rc;
}

/* Checks the image of len bytes in the slot; 0 if it is whole and its hash matches. */
static int verify(size_t len)
{
	const struct flash_area *fa;
	uint8_t hdr[32];
	uint8_t hash[32];
	struct flash_img_check fic = {.match = hash};
	uint16_t info[2];
	uint16_t tlv[2];
	size_t prot, off, end;
	int rc = -EINVAL;

	if (flash_area_open(SLOT, &fa) != 0) {
		return -EIO;
	}
	if (len < sizeof(hdr) || flash_area_read(fa, 0, hdr, sizeof(hdr)) != 0 ||
	    sys_get_le32(hdr) != IMAGE_MAGIC) {
		goto out;
	}
	prot = sys_get_le16(&hdr[10]);
	fic.clen = sys_get_le16(&hdr[8]) + sys_get_le32(&hdr[12]) + prot; /* hashed part */
	if (prot > 0 && (read_le16(fa, fic.clen - prot, info) != 0 ||
			 info[0] != TLV_PROT_INFO_MAGIC || info[1] != prot)) {
		goto out;
	}
	if (fic.clen + 4 > len || read_le16(fa, fic.clen, info) != 0 ||
	    info[0] != TLV_INFO_MAGIC || fic.clen + info[1] != len) {
		goto out;
	}
	end = fic.clen + info[1];
	for (off = fic.clen + 4; off + 4 <= end; off += 4 + tlv[1]) {
		if (read_le16(fa, off, tlv) != 0) {
			goto out;
		}
		if (tlv[0] == TLV_SHA256 && tlv[1] == sizeof(hash) && off + 4 + sizeof(hash) <= end) {
			rc = flash_area_read(fa, off + 4, hash, sizeof(hash));
			if (rc == 0) {
				rc = flash_img_check(&img, &fic, SLOT);
			}
			break;
		}
	}
out:
	flash_area_close(fa);
	return rc;
}

/* POST /iap/upload: the body streams into the slot; the check runs once all of it is in. */
static void upload(struct http_client_ctx *client, enum http_transaction_status status,
		   const struct http_request_ctx *req)
{
	bool last = status == HTTP_SERVER_REQUEST_DATA_FINAL;

	if (uploader != client) { /* a new upload */
		clear();
		uploader = client;
		st.upload = UPLOAD_IN_PROGRESS;
		/* HTTP/1 leaves content_len unset; the parser counts down what is left of the body */
		st.total = req->data_len + client->parser.content_length;
		write_err = flash_img_init_id(&img, SLOT);
	}
	if (write_err == 0) {
		write_err = flash_img_buffered_write(&img, req->data, req->data_len, last);
	}
	st.received = flash_img_bytes_written(&img);
	if (last) {
		uploader = NULL;
		st.upload = UPLOAD_READY;
		if (write_err == 0 && verify(st.received) == 0) {
			st.verified = true;
		} else {
			st.verify_failed = true;
			st.error_reason = "verify";
		}
	}
}

static void reboot_handler(struct k_work *work)
{
	ARG_UNUSED(work);
	sys_reboot(SYS_REBOOT_WARM);
}

static K_WORK_DELAYABLE_DEFINE(reboot_work, reboot_handler);

static int refusal(const char *reason)
{
	return snprintf(reply, sizeof(reply), "{\"ok\": false, \"reason\": \"%s\"}", reason);
}

static int route(enum http_method method, const char *path)
{
	bool measuring = dummy_mode() == DUMMY_MODE_MEASURE;

	if (method == HTTP_GET && strcmp(path, "/iap/prepare") == 0) {
		if (measuring) {
			return refusal("logger_running");
		}
		clear();
		if (boot_erase_img_bank(SLOT) != 0) {
			return refusal("erase_failed");
		}
		return snprintf(reply, sizeof(reply), "{\"ok\": true, \"reason\": \"slot_erased\"}");
	} else if (method == HTTP_GET && strcmp(path, "/iap/status") == 0) {
		return snprintf(reply, sizeof(reply),
				"{\"logger_active\": %s, \"upload_state\": \"%s\", "
				"\"upload_received\": %u, \"upload_total\": %u, "
				"\"verify_state\": \"%s\", \"verified\": %s, \"apply_ready\": %s, "
				"\"error_reason\": \"%s\"}",
				measuring ? "true" : "false", upload_names[st.upload],
				(unsigned)st.received, (unsigned)st.total,
				st.verified ? "verified" : (st.verify_failed ? "error" : "idle"),
				st.verified ? "true" : "false", st.verified ? "true" : "false",
				st.error_reason);
	} else if (method == HTTP_GET && strcmp(path, "/iap/apply") == 0) {
		if (measuring) {
			return refusal("logger_running");
		}
		if (!st.verified) {
			return refusal("image_not_verified");
		}
		if (boot_request_upgrade(BOOT_UPGRADE_PERMANENT) != 0) {
			return refusal("request_failed");
		}
		clear();
		k_work_schedule(&reboot_work, K_MSEC(100)); /* after the reply has left */
		return snprintf(reply, sizeof(reply), "{\"ok\": true, \"reason\": \"reboot_requested\"}");
	} else if (method == HTTP_POST && strcmp(path, "/iap/upload") == 0) {
		return snprintf(reply, sizeof(reply), "{\"ok\": true}");
	}
	return -ENOENT;
}

static int handler(struct http_client_ctx *client, enum http_transaction_status status,
		   const struct http_request_ctx *req, struct http_response_ctx *rsp,
		   void *user_data)
{
	const char *path = (const char *)client->url_buffer;
	bool is_upload = client->method == HTTP_POST && strcmp(path, "/iap/upload") == 0;
	int len;

	ARG_UNUSED(user_data);
	if (status == HTTP_SERVER_TRANSACTION_ABORTED && uploader == client) {
		uploader = NULL; /* the client went away mid-upload */
		st.upload = UPLOAD_ERROR;
		st.error_reason = "incomplete";
	}
	if (status == HTTP_SERVER_TRANSACTION_ABORTED ||
	    status == HTTP_SERVER_TRANSACTION_COMPLETE) {
		return 0;
	}
	if (is_upload) {
		upload(client, status, req);
	}
	if (status == HTTP_SERVER_REQUEST_DATA_MORE) {
		return 0;
	}
	len = route(client->method, path);
	rsp->status = len >= 0 ? HTTP_200_OK : HTTP_404_NOT_FOUND;
	if (len < 0) {
		len = snprintf(reply, sizeof(reply), "{\"error\": \"no such resource %.100s\"}", path);
	}
	rsp->body = (const uint8_t *)reply;
	rsp->body_len = MIN((size_t)len, sizeof(reply) - 1);
	rsp->final_chunk = true;
	return 0;
}

#define IAP_RESOURCE(name, path)                                                            \
	static struct http_resource_detail_dynamic name##_detail = {                        \
		.common = {                                                                 \
			.type = HTTP_RESOURCE_TYPE_DYNAMIC,                                 \
			.bitmask_of_supported_http_methods =                               \
				BIT(HTTP_GET) | BIT(HTTP_PUT) | BIT(HTTP_POST),             \
			.content_type = "application/json",                                 \
		},                                                                          \
		.cb = handler,                                                              \
	};                                                                                  \
	HTTP_RESOURCE_DEFINE(name##_resource, dummy_http, path, &name##_detail)

IAP_RESOURCE(iap_prepare, "/iap/prepare");
IAP_RESOURCE(iap_upload, "/iap/upload");
IAP_RESOURCE(iap_status, "/iap/status");
IAP_RESOURCE(iap_apply, "/iap/apply");
