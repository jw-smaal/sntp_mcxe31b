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
#define CLOCK_UI_DATE_ONLY_BUF_LEN	24U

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

void clock_ui_format_tz(int8_t utc_offset_hours, char *buf, size_t buf_len)
{
	if ((buf == NULL) || (buf_len == 0U)) {
		return;
	}

	if (utc_offset_hours == 0) {
		snprintf(buf, buf_len, "UTC");
	} else if (utc_offset_hours > 0) {
		snprintf(buf, buf_len, "UTC+%d", (int)utc_offset_hours);
	} else {
		snprintf(buf, buf_len, "UTC%d", (int)utc_offset_hours);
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
			snprintf(date_buf, date_buf_len, "%s   %s", date_only, tz_buf);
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
