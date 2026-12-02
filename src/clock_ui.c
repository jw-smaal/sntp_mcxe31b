/*
 * Copyright 2026 Jan-Willem Smaal <usenet@gispen.org>
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file clock_ui.c
 * @author Jan-Willem Smaal <usenet@gispen.org>
 * @date 2026-12-01
 * @brief LVGL clock display lifecycle and view switching controller.
 */

#include <errno.h>
#include <string.h>
#include <lvgl.h>
#include <lvgl_zephyr.h>
#include <zephyr/drivers/display.h>
#include <zephyr/logging/log.h>

#include "clock_ui.h"
#include "clock_ui_common.h"

LOG_MODULE_REGISTER(clock_ui, CONFIG_LOG_DEFAULT_LEVEL);

static void render_active_screen_locked(struct clock_ui_ctx *ctx,
					const struct clock_ui_state *state)
{
	if (ctx->mode == CLOCK_UI_MODE_LARGE) {
		clock_ui_large_render(&ctx->large_view, state,
				      ctx->utc_offset_hours);
	} else if (ctx->mode == CLOCK_UI_MODE_DTG) {
		clock_ui_dtg_render(&ctx->dtg_view, state,
				    ctx->utc_offset_hours, ctx->dtg_format);
	} else {
		clock_ui_verbose_render(&ctx->verbose_view, state,
					ctx->utc_offset_hours, ctx->dtg_format);
	}
}

static void on_screen_tapped(void *user_data)
{
	struct clock_ui_ctx *ctx = (struct clock_ui_ctx *)user_data;
	lv_obj_t *target_screen;

	if (ctx == NULL) {
		return;
	}

	if (ctx->mode == CLOCK_UI_MODE_VERBOSE) {
		ctx->mode = CLOCK_UI_MODE_LARGE;
		target_screen = ctx->large_view.screen;
		LOG_INF("Display mode: large clock");
	} else if (ctx->mode == CLOCK_UI_MODE_LARGE) {
		ctx->mode = CLOCK_UI_MODE_DTG;
		target_screen = ctx->dtg_view.screen;
		LOG_INF("Display mode: military DTG (Zulu)");
	} else {
		ctx->mode = CLOCK_UI_MODE_VERBOSE;
		target_screen = ctx->verbose_view.screen;
		LOG_INF("Display mode: verbose");
	}

	if (ctx->has_state) {
		render_active_screen_locked(ctx, &ctx->last_state);
	}

	lv_screen_load(target_screen);
}

static int8_t clamp_tz_offset(int8_t offset_hours)
{
	if (offset_hours < CLOCK_UI_TZ_MIN_HOURS) {
		return CLOCK_UI_TZ_MIN_HOURS;
	}

	if (offset_hours > CLOCK_UI_TZ_MAX_HOURS) {
		return CLOCK_UI_TZ_MAX_HOURS;
	}

	return offset_hours;
}

static void on_timezone_changed(int8_t offset_hours, void *user_data)
{
	struct clock_ui_ctx *ctx = (struct clock_ui_ctx *)user_data;
	char tz_buf[CLOCK_UI_TZ_BUF_LEN];
	bool changed;

	if (ctx == NULL) {
		return;
	}

	offset_hours = clamp_tz_offset(offset_hours);
	changed = (offset_hours != ctx->utc_offset_hours);
	ctx->utc_offset_hours = offset_hours;
	clock_ui_format_tz(ctx->utc_offset_hours, tz_buf, sizeof(tz_buf));
	LOG_INF("Display timezone: %s", tz_buf);

	if (ctx->has_state) {
		render_active_screen_locked(ctx, &ctx->last_state);
	}

	if (changed && (ctx->tz_changed_cb != NULL)) {
		ctx->tz_changed_cb(ctx->utc_offset_hours, ctx->tz_changed_user_data);
	}
}

static enum clock_ui_dtg_format sanitise_dtg_format(enum clock_ui_dtg_format dtg_format)
{
	if (dtg_format == CLOCK_UI_DTG_FMT_6_DIGIT) {
		return CLOCK_UI_DTG_FMT_6_DIGIT;
	}

	return CLOCK_UI_DTG_FMT_8_DIGIT;
}

static void on_dtg_format_changed(enum clock_ui_dtg_format dtg_format, void *user_data)
{
	struct clock_ui_ctx *ctx = (struct clock_ui_ctx *)user_data;
	bool changed;

	if (ctx == NULL) {
		return;
	}

	dtg_format = sanitise_dtg_format(dtg_format);
	changed = (dtg_format != ctx->dtg_format);
	ctx->dtg_format = dtg_format;
	LOG_INF("Display DTG format: %u-digit", (unsigned int)ctx->dtg_format);

	if (ctx->has_state) {
		render_active_screen_locked(ctx, &ctx->last_state);
	}

	if (changed && (ctx->dtg_changed_cb != NULL)) {
		ctx->dtg_changed_cb(ctx->dtg_format, ctx->dtg_changed_user_data);
	}
}

int clock_ui_init(struct clock_ui_ctx *ctx,
		  int8_t initial_utc_offset,
		  enum clock_ui_dtg_format initial_dtg_format,
		  clock_ui_tz_changed_cb_t tz_cb,
		  void *tz_user_data,
		  clock_ui_dtg_changed_cb_t dtg_cb,
		  void *dtg_user_data)
{
	int ret;

	if (ctx == NULL) {
		return -EINVAL;
	}

	memset(ctx, 0, sizeof(*ctx));
	ctx->mode = CLOCK_UI_MODE_VERBOSE;
	ctx->utc_offset_hours = clamp_tz_offset(initial_utc_offset);
	ctx->dtg_format = sanitise_dtg_format(initial_dtg_format);
	ctx->tz_changed_cb = tz_cb;
	ctx->tz_changed_user_data = tz_user_data;
	ctx->dtg_changed_cb = dtg_cb;
	ctx->dtg_changed_user_data = dtg_user_data;

	ctx->display_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
	if (!device_is_ready(ctx->display_dev)) {
		LOG_ERR("Display device not ready");
		return -ENODEV;
	}

	lvgl_lock();
	clock_ui_verbose_create(&ctx->verbose_view,
				ctx->utc_offset_hours, ctx->dtg_format,
				on_screen_tapped, ctx,
				on_timezone_changed, ctx,
				on_dtg_format_changed, ctx);
	clock_ui_large_create(&ctx->large_view, on_screen_tapped, ctx);
	clock_ui_dtg_create(&ctx->dtg_view, ctx->dtg_format, on_screen_tapped, ctx);
#ifndef CONFIG_LV_Z_RUN_LVGL_ON_WORKQUEUE
	lv_timer_handler();
#endif
	lvgl_unlock();

	ret = display_blanking_off(ctx->display_dev);
	if ((ret < 0) && (ret != -ENOSYS)) {
		LOG_ERR("Failed to disable display blanking (err %d)", ret);
		return ret;
	}

	return 0;
}

void clock_ui_update(struct clock_ui_ctx *ctx, const struct clock_ui_state *state)
{
	if ((ctx == NULL) || (state == NULL)) {
		return;
	}

	lvgl_lock();
	memcpy(&ctx->last_state, state, sizeof(ctx->last_state));
	ctx->has_state = true;
	render_active_screen_locked(ctx, &ctx->last_state);
	lvgl_unlock();
}

uint32_t clock_ui_process(void)
{
#ifndef CONFIG_LV_Z_RUN_LVGL_ON_WORKQUEUE
	uint32_t sleep_ms;

	lvgl_lock();
	sleep_ms = lv_timer_handler();
	lvgl_unlock();

	return sleep_ms;
#else
	return CLOCK_UI_WORKQUEUE_SLEEP_MS;
#endif
}
