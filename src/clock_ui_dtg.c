/*
 * Copyright 2026 Jan-Willem Smaal <usenet@gispen.org>
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file clock_ui_dtg.c
 * @author Jan-Willem Smaal <usenet@gispen.org>
 * @date 2026-12-02
 * @brief Military Date-Time Group (DTG) Zulu screen construction and rendering routines.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>
#include <lvgl.h>

#include "clock_ui.h"
#include "clock_ui_common.h"
#include "clock_ui_dtg.h"

/** @brief Unscaled width of the 8-digit DTG time label in pixels (fits "04444444Z"). */
#define CLOCK_UI_DTG_TIME_WIDTH_8_PX	292

/** @brief Unscaled width of the 6-digit DTG time label in pixels (fits "044444Z"). */
#define CLOCK_UI_DTG_TIME_WIDTH_6_PX	228

/** @brief Transform scale factor for the DTG time group label (256 = 1.0x, 384 = 1.5x). */
#define CLOCK_UI_DTG_TIME_SCALE		384

/** @brief Transform pivot percentage to scale around the widget centre. */
#define CLOCK_UI_DTG_PIVOT_PCT		50

/** @brief Top margin of the DTG header label in pixels. */
#define CLOCK_UI_DTG_HEADER_Y_OFFSET_PX	14

/** @brief Vertical offset of the DTG time group label from screen centre in pixels. */
#define CLOCK_UI_DTG_TIME_Y_OFFSET_PX	-48

/** @brief Vertical offset of the DTG month/year label from screen centre in pixels. */
#define CLOCK_UI_DTG_DATE_Y_OFFSET_PX	20

/** @brief Bottom offset of the local zone time label above the DOY footer in pixels. */
#define CLOCK_UI_DTG_LOCAL_Y_OFFSET_PX	-52

/** @brief Bottom offset of the DTG tactical footer label in pixels. */
#define CLOCK_UI_DTG_FOOTER_Y_OFFSET_PX	-22

/** @brief Pure black background colour for the DTG screen (24-bit hex RGB). */
#define CLOCK_UI_DTG_COLOR_BG		0x000000U

/** @brief Primary green foreground colour for DTG time and date (24-bit hex RGB). */
#define CLOCK_UI_DTG_COLOR_PRIMARY	0x22C55EU

/** @brief Muted green foreground colour for DTG header and synced footer (24-bit hex RGB). */
#define CLOCK_UI_DTG_COLOR_MUTED	0x16A34AU

/** @brief Amber status colour for pending synchronisation states (24-bit hex RGB). */
#define CLOCK_UI_DTG_COLOR_WAIT		0xF59E0BU

/** @brief Red status colour for Ethernet link-down state (24-bit hex RGB). */
#define CLOCK_UI_DTG_COLOR_ERR		0xEF4444U

/** @brief Inline LVGL recolour hex string for darker green day-of-month in DTG. */
#define CLOCK_UI_DTG_DAY_RECOLOR_HEX	"15803D"

/** @brief Inline LVGL recolour hex string for muted grey seconds in extended DTG. */
#define CLOCK_UI_DTG_SEC_RECOLOR_HEX	"64748B"

/** @brief Number of calendar months in the uppercase DTG month table. */
#define CLOCK_UI_DTG_MONTH_COUNT	12

/** @brief Base year offset of POSIX struct tm::tm_year. */
#define CLOCK_UI_DTG_TM_YEAR_BASE	1900

/** @brief Modulus to obtain the two-digit ACP 121 DTG year suffix. */
#define CLOCK_UI_DTG_CENTURY_MOD	100

/** @brief Offset to convert zero-based tm_mon (0..11) to ISO month (1..12). */
#define CLOCK_UI_DTG_MONTH_BASE		1

/** @brief Offset to convert zero-based tm_yday (0..365) to ordinal Day of Year (1..366). */
#define CLOCK_UI_DTG_DOY_BASE		1

/** @brief Buffer size for formatted extended DTG time string with inline recolour tags. */
#define CLOCK_UI_DTG_TIME_BUF_LEN	40U

/** @brief Buffer size for formatted DTG month and year string (e.g. "DEC 26"). */
#define CLOCK_UI_DTG_DATE_BUF_LEN	16U

/** @brief Buffer size for formatted local zone time string (e.g. "LOCAL (NOVEMBER) 21:37:29"). */
#define CLOCK_UI_DTG_LOCAL_BUF_LEN	48U

/** @brief Buffer size for fallback numeric UTC zone tag (e.g. "UTC+14"). */
#define CLOCK_UI_DTG_ZONE_TAG_LEN	12U

/** @brief Buffer size for formatted DTG footer line. */
#define CLOCK_UI_DTG_FOOTER_BUF_LEN	64U

/** @brief Uppercase English three-letter month abbreviations per ACP 121 DTG format. */
static const char *const clock_ui_dtg_months[CLOCK_UI_DTG_MONTH_COUNT] = {
	"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
	"JUL", "AUG", "SEP", "OCT", "NOV", "DEC"
};

static void dtg_screen_click_cb(lv_event_t *e)
{
	struct clock_ui_dtg_view *view =
		(struct clock_ui_dtg_view *)lv_event_get_user_data(e);

	if ((view != NULL) && (view->tap_cb != NULL)) {
		view->tap_cb(view->tap_user_data);
	}
}

static int32_t dtg_label_width_for_format(enum clock_ui_dtg_format dtg_format)
{
	if (dtg_format == CLOCK_UI_DTG_FMT_6_DIGIT) {
		return CLOCK_UI_DTG_TIME_WIDTH_6_PX;
	}

	return CLOCK_UI_DTG_TIME_WIDTH_8_PX;
}

static void format_local_zone_tag(int8_t utc_offset_hours, char *buf, size_t buf_len)
{
	const char *nato_name = clock_ui_tz_nato_name(utc_offset_hours);

	if (nato_name != NULL) {
		snprintf(buf, buf_len, "%s", nato_name);
	} else if (utc_offset_hours > 0) {
		snprintf(buf, buf_len, "UTC+%d", (int)utc_offset_hours);
	} else {
		snprintf(buf, buf_len, "UTC%d", (int)utc_offset_hours);
	}
}

void clock_ui_dtg_create(struct clock_ui_dtg_view *view,
			 enum clock_ui_dtg_format initial_dtg_format,
			 clock_ui_dtg_tap_cb_t tap_cb,
			 void *tap_user_data)
{
	if (view == NULL) {
		return;
	}

	if (initial_dtg_format == CLOCK_UI_DTG_FMT_6_DIGIT) {
		view->active_format = CLOCK_UI_DTG_FMT_6_DIGIT;
	} else {
		view->active_format = CLOCK_UI_DTG_FMT_8_DIGIT;
	}

	view->tap_cb = tap_cb;
	view->tap_user_data = tap_user_data;

	view->screen = lv_obj_create(NULL);
	lv_obj_set_style_bg_color(view->screen,
				  lv_color_hex(CLOCK_UI_DTG_COLOR_BG), LV_PART_MAIN);
	lv_obj_set_style_bg_opa(view->screen, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_set_scrollable(view->screen, false);
	lv_obj_add_event_cb(view->screen, dtg_screen_click_cb, LV_EVENT_CLICKED, view);

	view->header_label = lv_label_create(view->screen);
	lv_obj_set_style_text_font(view->header_label, &lv_font_montserrat_18, LV_PART_MAIN);
	lv_obj_set_style_text_color(view->header_label,
				    lv_color_hex(CLOCK_UI_DTG_COLOR_MUTED), LV_PART_MAIN);
	lv_obj_set_clickable(view->header_label, false);
	lv_label_set_text(view->header_label, "ZULU  /  NATO DTG");
	lv_obj_align(view->header_label, LV_ALIGN_TOP_MID, 0,
		     CLOCK_UI_DTG_HEADER_Y_OFFSET_PX);

	view->dtg_time_label = lv_label_create(view->screen);
	lv_obj_set_style_text_font(view->dtg_time_label, &lv_font_montserrat_48, LV_PART_MAIN);
	lv_obj_set_style_text_color(view->dtg_time_label,
				    lv_color_hex(CLOCK_UI_DTG_COLOR_PRIMARY), LV_PART_MAIN);
	lv_obj_set_style_text_align(view->dtg_time_label, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN);
	lv_obj_set_width(view->dtg_time_label,
			 dtg_label_width_for_format(view->active_format));
	lv_obj_set_style_transform_pivot_x(view->dtg_time_label,
					   LV_PCT(CLOCK_UI_DTG_PIVOT_PCT), LV_PART_MAIN);
	lv_obj_set_style_transform_pivot_y(view->dtg_time_label,
					   LV_PCT(CLOCK_UI_DTG_PIVOT_PCT), LV_PART_MAIN);
	lv_obj_set_style_transform_scale(view->dtg_time_label,
					 CLOCK_UI_DTG_TIME_SCALE, LV_PART_MAIN);
	lv_label_set_recolor(view->dtg_time_label, true);
	lv_obj_set_clickable(view->dtg_time_label, false);
	if (view->active_format == CLOCK_UI_DTG_FMT_6_DIGIT) {
		lv_label_set_text(view->dtg_time_label,
				  "#" CLOCK_UI_DTG_DAY_RECOLOR_HEX " --#----Z");
	} else {
		lv_label_set_text(view->dtg_time_label,
				  "#" CLOCK_UI_DTG_DAY_RECOLOR_HEX " --#----#"
				  CLOCK_UI_DTG_SEC_RECOLOR_HEX " --#Z");
	}
	lv_obj_align(view->dtg_time_label, LV_ALIGN_CENTER, 0,
		     CLOCK_UI_DTG_TIME_Y_OFFSET_PX);

	view->dtg_date_label = lv_label_create(view->screen);
	lv_obj_set_style_text_font(view->dtg_date_label, &lv_font_montserrat_48, LV_PART_MAIN);
	lv_obj_set_style_text_color(view->dtg_date_label,
				    lv_color_hex(CLOCK_UI_DTG_COLOR_PRIMARY), LV_PART_MAIN);
	lv_obj_set_clickable(view->dtg_date_label, false);
	lv_label_set_text(view->dtg_date_label, "--- --");
	lv_obj_align(view->dtg_date_label, LV_ALIGN_CENTER, 0,
		     CLOCK_UI_DTG_DATE_Y_OFFSET_PX);

	view->local_label = lv_label_create(view->screen);
	lv_obj_set_style_text_font(view->local_label, &lv_font_montserrat_24, LV_PART_MAIN);
	lv_obj_set_style_text_color(view->local_label,
				    lv_color_hex(CLOCK_UI_COLOR_TEXT_SECONDARY), LV_PART_MAIN);
	lv_obj_set_clickable(view->local_label, false);
	lv_label_set_text(view->local_label, "LOCAL (ZULU) --:--:--");
	lv_obj_align(view->local_label, LV_ALIGN_BOTTOM_MID, 0,
		     CLOCK_UI_DTG_LOCAL_Y_OFFSET_PX);

	view->footer_label = lv_label_create(view->screen);
	lv_obj_set_style_text_font(view->footer_label, &lv_font_montserrat_18, LV_PART_MAIN);
	lv_obj_set_style_text_color(view->footer_label,
				    lv_color_hex(CLOCK_UI_DTG_COLOR_WAIT), LV_PART_MAIN);
	lv_obj_set_clickable(view->footer_label, false);
	lv_label_set_text(view->footer_label, "AWAITING DHCP LEASE...");
	lv_obj_align(view->footer_label, LV_ALIGN_BOTTOM_MID, 0,
		     CLOCK_UI_DTG_FOOTER_Y_OFFSET_PX);

	view->subsec_dot = clock_ui_subsec_dot_create(view->screen,
						      CLOCK_UI_DTG_COLOR_PRIMARY);
}

void clock_ui_dtg_render(struct clock_ui_dtg_view *view,
			 const struct clock_ui_state *state,
			 int8_t utc_offset_hours,
			 enum clock_ui_dtg_format dtg_format)
{
	char time_buf[CLOCK_UI_DTG_TIME_BUF_LEN];
	char date_buf[CLOCK_UI_DTG_DATE_BUF_LEN];
	char local_buf[CLOCK_UI_DTG_LOCAL_BUF_LEN];
	char zone_tag[CLOCK_UI_DTG_ZONE_TAG_LEN];
	char footer_buf[CLOCK_UI_DTG_FOOTER_BUF_LEN];
	uint32_t footer_colour;

	if ((view == NULL) || (state == NULL)) {
		return;
	}

	if (dtg_format != view->active_format) {
		view->active_format = dtg_format;
		lv_obj_set_width(view->dtg_time_label,
				 dtg_label_width_for_format(dtg_format));
	}

	format_local_zone_tag(utc_offset_hours, zone_tag, sizeof(zone_tag));

	if (state->ntp_synced) {
		time_t epoch_sec = (time_t)state->unix_seconds;
		int64_t offset_sec = (int64_t)utc_offset_hours *
				     (int64_t)CLOCK_UI_SECONDS_PER_HOUR;
		time_t local_epoch = (time_t)((int64_t)state->unix_seconds + offset_sec);
		struct tm tm_utc;
		struct tm tm_local;
		const char *month_str;
		int full_year;
		int short_year;
		int doy;

		gmtime_r(&epoch_sec, &tm_utc);
		gmtime_r(&local_epoch, &tm_local);

		if ((tm_utc.tm_mon >= 0) && (tm_utc.tm_mon < CLOCK_UI_DTG_MONTH_COUNT)) {
			month_str = clock_ui_dtg_months[tm_utc.tm_mon];
		} else {
			month_str = "---";
		}

		full_year = tm_utc.tm_year + CLOCK_UI_DTG_TM_YEAR_BASE;
		short_year = full_year % CLOCK_UI_DTG_CENTURY_MOD;
		if (short_year < 0) {
			short_year = 0;
		}
		doy = tm_utc.tm_yday + CLOCK_UI_DTG_DOY_BASE;

		if (dtg_format == CLOCK_UI_DTG_FMT_6_DIGIT) {
			snprintf(time_buf, sizeof(time_buf), "#%s %02d#%02d%02dZ",
				 CLOCK_UI_DTG_DAY_RECOLOR_HEX, tm_utc.tm_mday,
				 tm_utc.tm_hour, tm_utc.tm_min);
		} else {
			snprintf(time_buf, sizeof(time_buf), "#%s %02d#%02d%02d#%s %02d#Z",
				 CLOCK_UI_DTG_DAY_RECOLOR_HEX, tm_utc.tm_mday,
				 tm_utc.tm_hour, tm_utc.tm_min,
				 CLOCK_UI_DTG_SEC_RECOLOR_HEX, tm_utc.tm_sec);
		}
		snprintf(date_buf, sizeof(date_buf), "%s %02d", month_str, short_year);
		snprintf(local_buf, sizeof(local_buf), "LOCAL (%s) %02d:%02d:%02d",
			 zone_tag, tm_local.tm_hour, tm_local.tm_min, tm_local.tm_sec);
		snprintf(footer_buf, sizeof(footer_buf), "DOY %03d   %04d-%02d-%02d   STRATUM %u",
			 doy, full_year, tm_utc.tm_mon + CLOCK_UI_DTG_MONTH_BASE,
			 tm_utc.tm_mday, (unsigned int)state->stratum);
		footer_colour = CLOCK_UI_DTG_COLOR_MUTED;
	} else {
		if (dtg_format == CLOCK_UI_DTG_FMT_6_DIGIT) {
			snprintf(time_buf, sizeof(time_buf), "#%s --#----Z",
				 CLOCK_UI_DTG_DAY_RECOLOR_HEX);
		} else {
			snprintf(time_buf, sizeof(time_buf), "#%s --#----#%s --#Z",
				 CLOCK_UI_DTG_DAY_RECOLOR_HEX,
				 CLOCK_UI_DTG_SEC_RECOLOR_HEX);
		}
		snprintf(date_buf, sizeof(date_buf), "--- --");
		snprintf(local_buf, sizeof(local_buf), "LOCAL (%s) --:--:--", zone_tag);

		if (!state->link_up) {
			snprintf(footer_buf, sizeof(footer_buf), "ETHERNET LINK DOWN");
			footer_colour = CLOCK_UI_DTG_COLOR_ERR;
		} else if (state->dhcp_bound) {
			snprintf(footer_buf, sizeof(footer_buf), "QUERYING NTP SERVER...");
			footer_colour = CLOCK_UI_DTG_COLOR_WAIT;
		} else {
			snprintf(footer_buf, sizeof(footer_buf), "AWAITING DHCP LEASE...");
			footer_colour = CLOCK_UI_DTG_COLOR_WAIT;
		}
	}

	clock_ui_update_label(view->dtg_time_label, time_buf);
	clock_ui_update_label(view->dtg_date_label, date_buf);
	clock_ui_update_label(view->local_label, local_buf);
	clock_ui_update_label(view->footer_label, footer_buf);

	if (!lv_color_eq(lv_obj_get_style_text_color(view->footer_label, LV_PART_MAIN),
			 lv_color_hex(footer_colour))) {
		lv_obj_set_style_text_color(view->footer_label,
					    lv_color_hex(footer_colour), LV_PART_MAIN);
	}

	clock_ui_subsec_dot_update(view->subsec_dot, state->ntp_synced, state->subsec_ms);
}
