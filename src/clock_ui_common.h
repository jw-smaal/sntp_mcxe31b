/*
 * Copyright 2026 Jan-Willem Smaal <usenet@gispen.org>
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file clock_ui_common.h
 * @author Jan-Willem Smaal <usenet@gispen.org>
 * @date 2026-12-01
 * @brief Shared palette, timezone formatting, and LVGL widget helpers for clock views.
 */

#ifndef CLOCK_UI_COMMON_H_
#define CLOCK_UI_COMMON_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <lvgl.h>

struct clock_ui_state;

/** @brief Display horizontal resolution in pixels (LCD-PAR-S035). */
#define CLOCK_UI_SCREEN_WIDTH		480

/** @brief Display vertical resolution in pixels (LCD-PAR-S035). */
#define CLOCK_UI_SCREEN_HEIGHT		320

/** @brief Minimum selectable UTC timezone offset in whole hours. */
#define CLOCK_UI_TZ_MIN_HOURS		(-12)

/** @brief Maximum selectable UTC timezone offset in whole hours. */
#define CLOCK_UI_TZ_MAX_HOURS		14

/** @brief Default UTC timezone offset in whole hours. */
#define CLOCK_UI_TZ_DEFAULT_HOURS	0

/** @brief Number of seconds in one hour. */
#define CLOCK_UI_SECONDS_PER_HOUR	3600

/** @brief Shared screen background colour (24-bit hex RGB). */
#define CLOCK_UI_COLOR_BG		0x0F172AU

/** @brief Primary foreground text colour (24-bit hex RGB). */
#define CLOCK_UI_COLOR_TEXT_PRIMARY	0xF8FAFCU

/** @brief Secondary foreground text colour (24-bit hex RGB). */
#define CLOCK_UI_COLOR_TEXT_SECONDARY	0xCBD5E1U

/** @brief Accent foreground colour for titles and indicators (24-bit hex RGB). */
#define CLOCK_UI_COLOR_TEXT_ACCENT	0x38BDF8U

/** @brief Buffer size for formatted time strings. */
#define CLOCK_UI_TIME_BUF_LEN		32U

/** @brief Buffer size for formatted date strings. */
#define CLOCK_UI_DATE_BUF_LEN		48U

/** @brief Buffer size for formatted timezone offset strings (e.g. "UTC+14"). */
#define CLOCK_UI_TZ_BUF_LEN		12U

/**
 * @brief Update an LVGL label only when its text content differs.
 *
 * @param label Pointer to the LVGL label widget.
 * @param text Null-terminated string to display.
 */
void clock_ui_update_label(lv_obj_t *label, const char *text);

/**
 * @brief Format a whole-hour UTC offset as "UTC", "UTC+N", or "UTC-N".
 *
 * @param utc_offset_hours Signed whole-hour offset from UTC (-12..+14).
 * @param buf Destination buffer for the formatted timezone string.
 * @param buf_len Size of @p buf in bytes.
 */
void clock_ui_format_tz(int8_t utc_offset_hours, char *buf, size_t buf_len);

/**
 * @brief Format time and date strings from the clock state with a UTC offset.
 *
 * @param state Pointer to the current clock state snapshot.
 * @param utc_offset_hours Signed whole-hour offset from UTC (-12..+14).
 * @param time_buf Destination buffer for the formatted time string.
 * @param time_buf_len Size of @p time_buf in bytes.
 * @param date_buf Destination buffer for the formatted date or status string.
 * @param date_buf_len Size of @p date_buf in bytes.
 * @param append_tz True to append the timezone label to the synced date string.
 */
void clock_ui_format_time_and_date(const struct clock_ui_state *state,
				   int8_t utc_offset_hours,
				   char *time_buf, size_t time_buf_len,
				   char *date_buf, size_t date_buf_len,
				   bool append_tz);

#endif /* CLOCK_UI_COMMON_H_ */
