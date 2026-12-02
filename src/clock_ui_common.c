/*
 * Copyright 2026 Jan-Willem Smaal <usenet@gispen.org>
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file clock_ui_common.c
 * @author Jan-Willem Smaal <usenet@gispen.org>
 * @date 2026-12-01
 * @brief Shared timezone formatting and LVGL widget helper routines for clock views.
 */

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "clock_ui.h"
#include "clock_ui_common.h"

/** @brief Intermediate buffer size for the formatted date without timezone suffix. */
#define CLOCK_UI_DATE_ONLY_BUF_LEN		24U

/** @brief Minimum whole-hour UTC offset with an assigned NATO military zone letter (Y). */
#define CLOCK_UI_NATO_TZ_MIN_HOURS		(-12)

/** @brief Maximum whole-hour UTC offset with an assigned NATO military zone letter (M). */
#define CLOCK_UI_NATO_TZ_MAX_HOURS		12

/** @brief Number of assigned NATO military time zones (UTC-12 through UTC+12). */
#define CLOCK_UI_NATO_TZ_COUNT			((CLOCK_UI_NATO_TZ_MAX_HOURS - \
						  CLOCK_UI_NATO_TZ_MIN_HOURS) + 1)

/** @brief Width of the bottom-edge sub-second runner blip in pixels. */
#define CLOCK_UI_SUBSEC_DOT_WIDTH_PX		12

/** @brief Height of the bottom-edge sub-second runner blip in pixels. */
#define CLOCK_UI_SUBSEC_DOT_HEIGHT_PX		6

/** @brief Corner radius of the bottom-edge sub-second runner blip in pixels. */
#define CLOCK_UI_SUBSEC_DOT_RADIUS_PX		2

/** @brief Margin between the bottom of the sub-second blip and the screen edge in pixels. */
#define CLOCK_UI_SUBSEC_DOT_BOTTOM_MARGIN_PX	3

/** @brief Vertical coordinate of the bottom-edge sub-second runner blip in pixels. */
#define CLOCK_UI_SUBSEC_DOT_Y_PX		(CLOCK_UI_SCREEN_HEIGHT - \
						 CLOCK_UI_SUBSEC_DOT_BOTTOM_MARGIN_PX - \
						 CLOCK_UI_SUBSEC_DOT_HEIGHT_PX)

/** @brief Maximum horizontal coordinate of the sub-second blip at the right edge in pixels. */
#define CLOCK_UI_SUBSEC_DOT_MAX_X_PX		(CLOCK_UI_SCREEN_WIDTH - \
						 CLOCK_UI_SUBSEC_DOT_WIDTH_PX)

/** @brief Initial duration in milliseconds at t = 0.0 s during which the blip stays hidden. */
#define CLOCK_UI_SUBSEC_DOT_HIDE_MS		40U

/** @brief Maximum millisecond value within a single second. */
#define CLOCK_UI_SUBSEC_MAX_MS			999U

/** @brief Visible sweep duration in milliseconds from left edge to right edge. */
#define CLOCK_UI_SUBSEC_ACTIVE_SPAN_MS		(CLOCK_UI_SUBSEC_MAX_MS - \
						 CLOCK_UI_SUBSEC_DOT_HIDE_MS)

/** @brief NATO ACP 121 phonetic zone names ordered from UTC-12 (Y) to UTC+12 (M). */
static const char *const clock_ui_nato_tz_names[CLOCK_UI_NATO_TZ_COUNT] = {
	"YANKEE",
	"X-RAY",
	"WHISKEY",
	"VICTOR",
	"UNIFORM",
	"TANGO",
	"SIERRA",
	"ROMEO",
	"QUEBEC",
	"PAPA",
	"OSCAR",
	"NOVEMBER",
	"ZULU",
	"ALPHA",
	"BRAVO",
	"CHARLIE",
	"DELTA",
	"ECHO",
	"FOXTROT",
	"GOLF",
	"HOTEL",
	"INDIA",
	"KILO",
	"LIMA",
	"MIKE"
};

void clock_ui_update_label(lv_obj_t *label, const char *text)
{
	const char *current;

	if ((label == NULL) || (text == NULL)) {
		return;
	}

	current = lv_label_get_text(label);
	if ((current == NULL) || (strcmp(current, text) != 0)) {
		lv_label_set_text(label, text);
	}
}

const char *clock_ui_tz_nato_name(int8_t utc_offset_hours)
{
	if ((utc_offset_hours < CLOCK_UI_NATO_TZ_MIN_HOURS) ||
	    (utc_offset_hours > CLOCK_UI_NATO_TZ_MAX_HOURS)) {
		return NULL;
	}

	return clock_ui_nato_tz_names[utc_offset_hours - CLOCK_UI_NATO_TZ_MIN_HOURS];
}

void clock_ui_format_tz(int8_t utc_offset_hours, char *buf, size_t buf_len)
{
	const char *nato_name;

	if ((buf == NULL) || (buf_len == 0U)) {
		return;
	}

	nato_name = clock_ui_tz_nato_name(utc_offset_hours);

	if (utc_offset_hours == 0) {
		if (nato_name != NULL) {
			snprintf(buf, buf_len, "UTC %s", nato_name);
		} else {
			snprintf(buf, buf_len, "UTC");
		}
	} else if (utc_offset_hours > 0) {
		if (nato_name != NULL) {
			snprintf(buf, buf_len, "UTC+%d %s", (int)utc_offset_hours, nato_name);
		} else {
			snprintf(buf, buf_len, "UTC+%d", (int)utc_offset_hours);
		}
	} else {
		if (nato_name != NULL) {
			snprintf(buf, buf_len, "UTC%d %s", (int)utc_offset_hours, nato_name);
		} else {
			snprintf(buf, buf_len, "UTC%d", (int)utc_offset_hours);
		}
	}
}

void clock_ui_format_time_and_date(const struct clock_ui_state *state,
				   int8_t utc_offset_hours,
				   char *time_buf, size_t time_buf_len,
				   char *date_buf, size_t date_buf_len,
				   bool append_tz)
{
	if ((state == NULL) || (time_buf == NULL) || (date_buf == NULL)) {
		return;
	}

	if (state->ntp_synced) {
		int64_t offset_sec = (int64_t)utc_offset_hours *
				     (int64_t)CLOCK_UI_SECONDS_PER_HOUR;
		int64_t adjusted_sec = (int64_t)state->unix_seconds + offset_sec;
		time_t epoch_sec = (time_t)adjusted_sec;
		struct tm tm_local;

		gmtime_r(&epoch_sec, &tm_local);
		snprintf(time_buf, time_buf_len, "%02d:%02d:%02d",
			 tm_local.tm_hour, tm_local.tm_min, tm_local.tm_sec);
		if (append_tz) {
			char date_only[CLOCK_UI_DATE_ONLY_BUF_LEN];
			char tz_buf[CLOCK_UI_TZ_BUF_LEN];

			strftime(date_only, sizeof(date_only), "%a, %d %b %Y", &tm_local);
			clock_ui_format_tz(utc_offset_hours, tz_buf, sizeof(tz_buf));
			snprintf(date_buf, date_buf_len, "%s  %s", date_only, tz_buf);
		} else {
			strftime(date_buf, date_buf_len, "%a, %d %b %Y", &tm_local);
		}
	} else {
		snprintf(time_buf, time_buf_len, "--:--:--");
		if (!state->link_up) {
			snprintf(date_buf, date_buf_len, "Ethernet link down");
		} else if (state->dhcp_bound) {
			snprintf(date_buf, date_buf_len, "Querying NTP server...");
		} else {
			snprintf(date_buf, date_buf_len, "Waiting for Ethernet DHCP...");
		}
	}
}

lv_obj_t *clock_ui_subsec_dot_create(lv_obj_t *parent, uint32_t colour_hex)
{
	lv_obj_t *dot;

	if (parent == NULL) {
		return NULL;
	}

	dot = lv_obj_create(parent);
	lv_obj_set_size(dot, CLOCK_UI_SUBSEC_DOT_WIDTH_PX, CLOCK_UI_SUBSEC_DOT_HEIGHT_PX);
	lv_obj_set_pos(dot, 0, CLOCK_UI_SUBSEC_DOT_Y_PX);
	lv_obj_set_style_bg_color(dot, lv_color_hex(colour_hex), LV_PART_MAIN);
	lv_obj_set_style_bg_opa(dot, LV_OPA_70, LV_PART_MAIN);
	lv_obj_set_style_border_width(dot, 0, LV_PART_MAIN);
	lv_obj_set_style_pad_all(dot, 0, LV_PART_MAIN);
	lv_obj_set_style_radius(dot, CLOCK_UI_SUBSEC_DOT_RADIUS_PX, LV_PART_MAIN);
	lv_obj_set_scrollable(dot, false);
	lv_obj_set_clickable(dot, false);
	lv_obj_set_hidden(dot, true);

	return dot;
}

void clock_ui_subsec_dot_update(lv_obj_t *dot, bool ntp_synced, uint16_t subsec_ms)
{
	int32_t x_pos;

	if (dot == NULL) {
		return;
	}

	if ((!ntp_synced) || (subsec_ms < CLOCK_UI_SUBSEC_DOT_HIDE_MS)) {
		if (!lv_obj_is_hidden(dot)) {
			lv_obj_set_hidden(dot, true);
		}
		return;
	}

	if (subsec_ms > CLOCK_UI_SUBSEC_MAX_MS) {
		subsec_ms = CLOCK_UI_SUBSEC_MAX_MS;
	}

	x_pos = (int32_t)(((uint32_t)(subsec_ms - CLOCK_UI_SUBSEC_DOT_HIDE_MS) *
			   (uint32_t)CLOCK_UI_SUBSEC_DOT_MAX_X_PX) /
			  CLOCK_UI_SUBSEC_ACTIVE_SPAN_MS);

	if (lv_obj_get_x(dot) != x_pos) {
		lv_obj_set_x(dot, x_pos);
	}

	if (lv_obj_is_hidden(dot)) {
		lv_obj_set_hidden(dot, false);
	}
}
