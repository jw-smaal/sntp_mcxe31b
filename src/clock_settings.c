/*
 * Copyright 2026 Jan-Willem Smaal <usenet@gispen.org>
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file clock_settings.c
 * @author Jan-Willem Smaal <usenet@gispen.org>
 * @date 2026-12-01
 * @brief Non-volatile UTC timezone offset storage backed by Zephyr Settings and ZMS.
 */

#include <errno.h>
#include <string.h>
#include <zephyr/logging/log.h>
#include <zephyr/settings/settings.h>

#include "clock_settings.h"
#include "clock_ui_common.h"

LOG_MODULE_REGISTER(clock_settings, CONFIG_LOG_DEFAULT_LEVEL);

static bool is_valid_tz_offset(int8_t offset_hours)
{
	if ((offset_hours < CLOCK_UI_TZ_MIN_HOURS) ||
	    (offset_hours > CLOCK_UI_TZ_MAX_HOURS)) {
		return false;
	}

	return true;
}

static void save_tz_work_handler(struct k_work *work)
{
	struct clock_settings_ctx *ctx = CONTAINER_OF(work, struct clock_settings_ctx,
						      save_work);
	char tz_buf[CLOCK_UI_TZ_BUF_LEN];
	int8_t offset_hours;
	int ret;

	k_mutex_lock(&ctx->lock, K_FOREVER);
	offset_hours = ctx->pending_utc_offset;
	k_mutex_unlock(&ctx->lock);

	ret = settings_save_one(CLOCK_SETTINGS_KEY_UTC_OFFSET,
				&offset_hours, sizeof(offset_hours));
	clock_ui_format_tz(offset_hours, tz_buf, sizeof(tz_buf));
	if (ret < 0) {
		LOG_ERR("Failed to persist timezone %s (err %d)", tz_buf, ret);
		return;
	}

	LOG_INF("Persisted timezone %s to ZMS", tz_buf);
}

int clock_settings_init(struct clock_settings_ctx *ctx, int8_t *utc_offset_out)
{
	char tz_buf[CLOCK_UI_TZ_BUF_LEN];
	int8_t loaded_offset = CLOCK_UI_TZ_DEFAULT_HOURS;
	ssize_t read_len;
	int ret;

	if ((ctx == NULL) || (utc_offset_out == NULL)) {
		return -EINVAL;
	}

	memset(ctx, 0, sizeof(*ctx));
	k_mutex_init(&ctx->lock);
	k_work_init(&ctx->save_work, save_tz_work_handler);
	ctx->pending_utc_offset = CLOCK_UI_TZ_DEFAULT_HOURS;
	*utc_offset_out = CLOCK_UI_TZ_DEFAULT_HOURS;

	ret = settings_subsys_init();
	if (ret < 0) {
		LOG_ERR("Settings subsystem initialisation failed (err %d)", ret);
		return ret;
	}

	ctx->initialized = true;

	read_len = settings_load_one(CLOCK_SETTINGS_KEY_UTC_OFFSET,
				     &loaded_offset, sizeof(loaded_offset));
	if (read_len < 0) {
		LOG_WRN("Failed to read %s (err %d); using default UTC",
			CLOCK_SETTINGS_KEY_UTC_OFFSET, (int)read_len);
		return 0;
	}

	if (read_len == 0) {
		LOG_INF("No persisted timezone found; defaulting to UTC");
		return 0;
	}

	if ((read_len != (ssize_t)sizeof(loaded_offset)) ||
	    !is_valid_tz_offset(loaded_offset)) {
		LOG_WRN("Ignoring invalid persisted timezone (len %d, val %d); defaulting to UTC",
			(int)read_len, (int)loaded_offset);
		return 0;
	}

	ctx->pending_utc_offset = loaded_offset;
	*utc_offset_out = loaded_offset;
	clock_ui_format_tz(loaded_offset, tz_buf, sizeof(tz_buf));
	LOG_INF("Loaded persisted timezone: %s", tz_buf);

	return 0;
}

int clock_settings_save_tz_async(struct clock_settings_ctx *ctx,
				 int8_t utc_offset_hours)
{
	int ret;

	if (ctx == NULL) {
		return -EINVAL;
	}

	if (!ctx->initialized) {
		return -ENODEV;
	}

	if (!is_valid_tz_offset(utc_offset_hours)) {
		return -ERANGE;
	}

	k_mutex_lock(&ctx->lock, K_FOREVER);
	ctx->pending_utc_offset = utc_offset_hours;
	k_mutex_unlock(&ctx->lock);

	ret = k_work_submit(&ctx->save_work);
	if (ret < 0) {
		LOG_ERR("Failed to queue timezone save work (err %d)", ret);
		return ret;
	}

	return 0;
}
