/*
 * Copyright 2026 Jan-Willem Smaal <usenet@gispen.org>
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file clock_ui_verbose.c
 * @author Jan-Willem Smaal <usenet@gispen.org>
 * @date 2026-12-01
 * @brief Verbose dashboard screen construction and rendering routines.
 */

#include <stdint.h>
#include <stdio.h>
#include <lvgl.h>

#include "clock_ui.h"
#include "clock_ui_common.h"
#include "clock_ui_verbose.h"
#include "ntp.h"

/** @brief Outer screen padding in pixels. */
#define CLOCK_UI_MARGIN_PX		10

/** @brief Header bar height in pixels. */
#define CLOCK_UI_HEADER_HEIGHT_PX	44

/** @brief Clock card height in pixels. */
#define CLOCK_UI_CLOCK_HEIGHT_PX	148

/** @brief Info card height in pixels. */
#define CLOCK_UI_INFO_HEIGHT_PX		96

/** @brief Corner radius for UI cards in pixels. */
#define CLOCK_UI_CARD_RADIUS_PX		8

/** @brief Vertical offset of the centre clock card in pixels. */
#define CLOCK_UI_CLOCK_Y_OFFSET_PX	62

/** @brief Vertical offset of the footer info card in pixels. */
#define CLOCK_UI_INFO_Y_OFFSET_PX	216

/** @brief Width of each horizontal card in pixels. */
#define CLOCK_UI_CARD_WIDTH_PX		(CLOCK_UI_SCREEN_WIDTH - (2 * CLOCK_UI_MARGIN_PX))

/** @brief Internal padding inside cards in pixels. */
#define CLOCK_UI_CARD_PAD_PX		10

/** @brief Border width for UI cards in pixels. */
#define CLOCK_UI_CARD_BORDER_PX		1

/** @brief Vertical offset of the date label inside the clock card in pixels. */
#define CLOCK_UI_DATE_Y_OFFSET_PX	-14

/** @brief Fixed width of the left-aligned date label inside the clock card in pixels. */
#define CLOCK_UI_DATE_WIDTH_PX		220

/** @brief Vertical offset of the time label inside the clock card in pixels. */
#define CLOCK_UI_TIME_Y_OFFSET_PX	12

/** @brief Horizontal offset of the left-aligned time label inside the clock card in pixels. */
#define CLOCK_UI_TIME_X_OFFSET_PX	14

/** @brief Width of the timezone selector dropdown in pixels. */
#define CLOCK_UI_TZ_DD_WIDTH_PX		192

/** @brief Height of the timezone selector dropdown in pixels. */
#define CLOCK_UI_TZ_DD_HEIGHT_PX	44

/** @brief Horizontal offset of the right-aligned timezone dropdown in pixels. */
#define CLOCK_UI_TZ_DD_X_OFFSET_PX	-10

/** @brief Vertical offset of the timezone dropdown inside the clock card in pixels. */
#define CLOCK_UI_TZ_DD_Y_OFFSET_PX	12

/** @brief Height of the DTG format toggle button in pixels. */
#define CLOCK_UI_DTG_BTN_HEIGHT_PX	40

/** @brief Bottom vertical offset of the DTG format toggle button inside the clock card. */
#define CLOCK_UI_DTG_BTN_Y_OFFSET_PX	-10

/** @brief Corner radius of the timezone dropdown button and list in pixels. */
#define CLOCK_UI_TZ_DD_RADIUS_PX	6

/** @brief Maximum popup height of the timezone dropdown list in pixels. */
#define CLOCK_UI_TZ_LIST_MAX_HEIGHT_PX	170

/** @brief Default option index corresponding to UTC+0 inside the timezone dropdown. */
#define CLOCK_UI_TZ_DEFAULT_IDX		((uint32_t)(CLOCK_UI_TZ_DEFAULT_HOURS - \
						    CLOCK_UI_TZ_MIN_HOURS))

/** @brief Line spacing between footer text rows in pixels. */
#define CLOCK_UI_INFO_ROW_STEP_PX	24

/** @brief Verbose view colour palette (24-bit hex RGB values). */
#define CLOCK_UI_COLOR_CARD		0x1E293BU
#define CLOCK_UI_COLOR_BORDER		0x334155U
#define CLOCK_UI_COLOR_STATUS_OK	0x22C55EU
#define CLOCK_UI_COLOR_STATUS_WAIT	0xF59E0BU
#define CLOCK_UI_COLOR_STATUS_ERR	0xEF4444U

/** @brief Microseconds per millisecond conversion factor. */
#define CLOCK_UI_USEC_PER_MSEC		1000U

/** @brief Centi-milliseconds divisor for two-decimal display formatting. */
#define CLOCK_UI_USEC_CENTI_DIV		10U

/** @brief Buffer size for formatted info footer lines. */
#define CLOCK_UI_INFO_BUF_LEN		96U

/** @brief Static newline-separated timezone options ordered from UTC-12 to UTC+14. */
static const char clock_ui_tz_options[] =
	"UTC-12 YANKEE\nUTC-11 X-RAY\nUTC-10 WHISKEY\n"
	"UTC-9 VICTOR\nUTC-8 UNIFORM\nUTC-7 TANGO\n"
	"UTC-6 SIERRA\nUTC-5 ROMEO\nUTC-4 QUEBEC\n"
	"UTC-3 PAPA\nUTC-2 OSCAR\nUTC-1 NOVEMBER\n"
	"UTC ZULU\n"
	"UTC+1 ALPHA\nUTC+2 BRAVO\nUTC+3 CHARLIE\n"
	"UTC+4 DELTA\nUTC+5 ECHO\nUTC+6 FOXTROT\n"
	"UTC+7 GOLF\nUTC+8 HOTEL\nUTC+9 INDIA\n"
	"UTC+10 KILO\nUTC+11 LIMA\nUTC+12 MIKE\n"
	"UTC+13\nUTC+14";

static void style_card_panel(lv_obj_t *panel, int32_t width, int32_t height, int32_t y_offset)
{
	lv_obj_set_size(panel, width, height);
	lv_obj_align(panel, LV_ALIGN_TOP_MID, 0, y_offset);
	lv_obj_set_style_bg_color(panel, lv_color_hex(CLOCK_UI_COLOR_CARD), LV_PART_MAIN);
	lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_set_style_border_color(panel, lv_color_hex(CLOCK_UI_COLOR_BORDER), LV_PART_MAIN);
	lv_obj_set_style_border_width(panel, CLOCK_UI_CARD_BORDER_PX, LV_PART_MAIN);
	lv_obj_set_style_radius(panel, CLOCK_UI_CARD_RADIUS_PX, LV_PART_MAIN);
	lv_obj_set_style_pad_all(panel, CLOCK_UI_CARD_PAD_PX, LV_PART_MAIN);
	lv_obj_set_scrollable(panel, false);
	lv_obj_set_clickable(panel, false);
}

static void style_tz_dropdown_list(lv_obj_t *list)
{
	lv_style_selector_t sel_checked = (lv_style_selector_t)LV_PART_SELECTED |
					  (lv_style_selector_t)LV_STATE_CHECKED;
	lv_style_selector_t sel_pressed = (lv_style_selector_t)LV_PART_SELECTED |
					  (lv_style_selector_t)LV_STATE_PRESSED;

	if (list == NULL) {
		return;
	}

	lv_obj_set_style_bg_color(list, lv_color_hex(CLOCK_UI_COLOR_BG), LV_PART_MAIN);
	lv_obj_set_style_bg_opa(list, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_set_style_border_color(list, lv_color_hex(CLOCK_UI_COLOR_BORDER), LV_PART_MAIN);
	lv_obj_set_style_border_width(list, CLOCK_UI_CARD_BORDER_PX, LV_PART_MAIN);
	lv_obj_set_style_radius(list, CLOCK_UI_TZ_DD_RADIUS_PX, LV_PART_MAIN);
	lv_obj_set_style_text_color(list, lv_color_hex(CLOCK_UI_COLOR_TEXT_PRIMARY),
				    LV_PART_MAIN);
	lv_obj_set_style_text_font(list, &lv_font_montserrat_16, LV_PART_MAIN);
	lv_obj_set_style_max_height(list, CLOCK_UI_TZ_LIST_MAX_HEIGHT_PX, LV_PART_MAIN);

	lv_obj_set_style_bg_color(list, lv_color_hex(CLOCK_UI_COLOR_TEXT_ACCENT), sel_checked);
	lv_obj_set_style_bg_opa(list, LV_OPA_COVER, sel_checked);
	lv_obj_set_style_text_color(list, lv_color_hex(CLOCK_UI_COLOR_BG), sel_checked);

	lv_obj_set_style_bg_color(list, lv_color_hex(CLOCK_UI_COLOR_CARD), sel_pressed);
	lv_obj_set_style_bg_opa(list, LV_OPA_COVER, sel_pressed);
	lv_obj_set_style_text_color(list, lv_color_hex(CLOCK_UI_COLOR_TEXT_PRIMARY), sel_pressed);
}

static void verbose_screen_event_cb(lv_event_t *e)
{
	struct clock_ui_verbose_view *view =
		(struct clock_ui_verbose_view *)lv_event_get_user_data(e);
	lv_event_code_t code = lv_event_get_code(e);

	if (view == NULL) {
		return;
	}

	if (code == LV_EVENT_PRESSED) {
		if (view->tz_dropdown != NULL) {
			view->suppress_next_click = lv_dropdown_is_open(view->tz_dropdown);
		} else {
			view->suppress_next_click = false;
		}
	} else if (code == LV_EVENT_CLICKED) {
		if (view->suppress_next_click) {
			view->suppress_next_click = false;
			return;
		}

		if (view->tap_cb != NULL) {
			view->tap_cb(view->tap_user_data);
		}
	}
}

static void tz_dropdown_event_cb(lv_event_t *e)
{
	struct clock_ui_verbose_view *view =
		(struct clock_ui_verbose_view *)lv_event_get_user_data(e);
	lv_obj_t *dd = (lv_obj_t *)lv_event_get_target(e);
	lv_event_code_t code = lv_event_get_code(e);

	if ((view == NULL) || (dd == NULL)) {
		return;
	}

	if (code == LV_EVENT_READY) {
		style_tz_dropdown_list(lv_dropdown_get_list(dd));
	} else if (code == LV_EVENT_VALUE_CHANGED) {
		uint32_t sel = lv_dropdown_get_selected(dd);
		int32_t offset = (int32_t)sel + CLOCK_UI_TZ_MIN_HOURS;

		if (offset < CLOCK_UI_TZ_MIN_HOURS) {
			offset = CLOCK_UI_TZ_MIN_HOURS;
		} else if (offset > CLOCK_UI_TZ_MAX_HOURS) {
			offset = CLOCK_UI_TZ_MAX_HOURS;
		}

		if (view->tz_cb != NULL) {
			view->tz_cb((int8_t)offset, view->tz_user_data);
		}
	}
}

static const char *dtg_format_button_text(enum clock_ui_dtg_format dtg_format)
{
	if (dtg_format == CLOCK_UI_DTG_FMT_6_DIGIT) {
		return "DTG: 6-DIGIT";
	}

	return "DTG: 8-DIGIT";
}

static void dtg_btn_event_cb(lv_event_t *e)
{
	struct clock_ui_verbose_view *view =
		(struct clock_ui_verbose_view *)lv_event_get_user_data(e);
	enum clock_ui_dtg_format next_fmt;

	if (view == NULL) {
		return;
	}

	if (view->dtg_format == CLOCK_UI_DTG_FMT_6_DIGIT) {
		next_fmt = CLOCK_UI_DTG_FMT_8_DIGIT;
	} else {
		next_fmt = CLOCK_UI_DTG_FMT_6_DIGIT;
	}

	view->dtg_format = next_fmt;
	clock_ui_update_label(view->dtg_btn_label, dtg_format_button_text(next_fmt));

	if (view->dtg_cb != NULL) {
		view->dtg_cb(next_fmt, view->dtg_user_data);
	}
}

static uint32_t select_status_colour(const struct clock_ui_state *state)
{
	if (!state->link_up) {
		return CLOCK_UI_COLOR_STATUS_ERR;
	}

	if (!state->dhcp_bound) {
		return CLOCK_UI_COLOR_STATUS_WAIT;
	}

	if (!state->ntp_synced) {
		return CLOCK_UI_COLOR_STATUS_WAIT;
	}

	if ((state->stratum == NTP_STRATUM_KOD) || (state->stratum > NTP_STRATUM_MAX_VALID)) {
		return CLOCK_UI_COLOR_STATUS_ERR;
	}

	if (state->stratum <= NTP_STRATUM_SECONDARY_GOOD_MAX) {
		return CLOCK_UI_COLOR_STATUS_OK;
	}

	return CLOCK_UI_COLOR_STATUS_WAIT;
}

void clock_ui_verbose_create(struct clock_ui_verbose_view *view,
			     int8_t initial_utc_offset,
			     enum clock_ui_dtg_format initial_dtg_format,
			     clock_ui_verbose_tap_cb_t tap_cb,
			     void *tap_user_data,
			     clock_ui_verbose_tz_cb_t tz_cb,
			     void *tz_user_data,
			     clock_ui_verbose_dtg_cb_t dtg_cb,
			     void *dtg_user_data)
{
	uint32_t initial_tz_idx;

	if (view == NULL) {
		return;
	}

	if ((initial_utc_offset >= CLOCK_UI_TZ_MIN_HOURS) &&
	    (initial_utc_offset <= CLOCK_UI_TZ_MAX_HOURS)) {
		initial_tz_idx = (uint32_t)(initial_utc_offset - CLOCK_UI_TZ_MIN_HOURS);
	} else {
		initial_tz_idx = CLOCK_UI_TZ_DEFAULT_IDX;
	}

	if (initial_dtg_format == CLOCK_UI_DTG_FMT_6_DIGIT) {
		view->dtg_format = CLOCK_UI_DTG_FMT_6_DIGIT;
	} else {
		view->dtg_format = CLOCK_UI_DTG_FMT_8_DIGIT;
	}

	view->suppress_next_click = false;
	view->tap_cb = tap_cb;
	view->tap_user_data = tap_user_data;
	view->tz_cb = tz_cb;
	view->tz_user_data = tz_user_data;
	view->dtg_cb = dtg_cb;
	view->dtg_user_data = dtg_user_data;

	view->screen = lv_screen_active();
	lv_obj_set_style_bg_color(view->screen, lv_color_hex(CLOCK_UI_COLOR_BG), LV_PART_MAIN);
	lv_obj_set_style_bg_opa(view->screen, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_set_scrollable(view->screen, false);
	lv_obj_add_event_cb(view->screen, verbose_screen_event_cb, LV_EVENT_PRESSED, view);
	lv_obj_add_event_cb(view->screen, verbose_screen_event_cb, LV_EVENT_CLICKED, view);

	/* Header bar */
	view->header_panel = lv_obj_create(view->screen);
	style_card_panel(view->header_panel, CLOCK_UI_CARD_WIDTH_PX,
			 CLOCK_UI_HEADER_HEIGHT_PX, CLOCK_UI_MARGIN_PX);

	view->title_label = lv_label_create(view->header_panel);
	lv_obj_set_style_text_font(view->title_label, &lv_font_montserrat_18, LV_PART_MAIN);
	lv_obj_set_style_text_color(view->title_label,
				    lv_color_hex(CLOCK_UI_COLOR_TEXT_ACCENT), LV_PART_MAIN);
	lv_label_set_text(view->title_label, "NTP reference by J-W");
	lv_obj_align(view->title_label, LV_ALIGN_LEFT_MID, 0, 0);

	view->sync_badge_label = lv_label_create(view->header_panel);
	lv_obj_set_style_text_font(view->sync_badge_label, &lv_font_montserrat_16, LV_PART_MAIN);
	lv_obj_set_style_text_color(view->sync_badge_label,
				    lv_color_hex(CLOCK_UI_COLOR_STATUS_WAIT), LV_PART_MAIN);
	lv_label_set_text(view->sync_badge_label, "WAIT DHCP");
	lv_obj_align(view->sync_badge_label, LV_ALIGN_RIGHT_MID, 0, 0);

	/* Main clock panel */
	view->clock_panel = lv_obj_create(view->screen);
	style_card_panel(view->clock_panel, CLOCK_UI_CARD_WIDTH_PX,
			 CLOCK_UI_CLOCK_HEIGHT_PX, CLOCK_UI_CLOCK_Y_OFFSET_PX);

	view->time_label = lv_label_create(view->clock_panel);
	lv_obj_set_style_text_font(view->time_label, &lv_font_montserrat_48, LV_PART_MAIN);
	lv_obj_set_style_text_color(view->time_label,
				    lv_color_hex(CLOCK_UI_COLOR_TEXT_PRIMARY), LV_PART_MAIN);
	lv_label_set_text(view->time_label, "--:--:--");
	lv_obj_align(view->time_label, LV_ALIGN_TOP_LEFT,
		     CLOCK_UI_TIME_X_OFFSET_PX, CLOCK_UI_TIME_Y_OFFSET_PX);

	view->tz_dropdown = lv_dropdown_create(view->clock_panel);
	lv_dropdown_set_options_static(view->tz_dropdown, clock_ui_tz_options);
	lv_dropdown_set_selected(view->tz_dropdown, initial_tz_idx);
	lv_dropdown_set_dir(view->tz_dropdown, LV_DIR_BOTTOM);
	lv_obj_set_size(view->tz_dropdown, CLOCK_UI_TZ_DD_WIDTH_PX, CLOCK_UI_TZ_DD_HEIGHT_PX);
	lv_obj_set_style_bg_color(view->tz_dropdown, lv_color_hex(CLOCK_UI_COLOR_BG),
				  LV_PART_MAIN);
	lv_obj_set_style_bg_opa(view->tz_dropdown, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_set_style_border_color(view->tz_dropdown, lv_color_hex(CLOCK_UI_COLOR_BORDER),
				      LV_PART_MAIN);
	lv_obj_set_style_border_width(view->tz_dropdown, CLOCK_UI_CARD_BORDER_PX, LV_PART_MAIN);
	lv_obj_set_style_radius(view->tz_dropdown, CLOCK_UI_TZ_DD_RADIUS_PX, LV_PART_MAIN);
	lv_obj_set_style_text_font(view->tz_dropdown, &lv_font_montserrat_16, LV_PART_MAIN);
	lv_obj_set_style_text_color(view->tz_dropdown,
				    lv_color_hex(CLOCK_UI_COLOR_TEXT_PRIMARY), LV_PART_MAIN);
	lv_obj_set_style_text_color(view->tz_dropdown,
				    lv_color_hex(CLOCK_UI_COLOR_TEXT_ACCENT), LV_PART_INDICATOR);
	lv_obj_align(view->tz_dropdown, LV_ALIGN_TOP_RIGHT,
		     CLOCK_UI_TZ_DD_X_OFFSET_PX, CLOCK_UI_TZ_DD_Y_OFFSET_PX);
	lv_obj_add_event_cb(view->tz_dropdown, tz_dropdown_event_cb, LV_EVENT_READY, view);
	lv_obj_add_event_cb(view->tz_dropdown, tz_dropdown_event_cb, LV_EVENT_VALUE_CHANGED, view);

	view->dtg_btn = lv_button_create(view->clock_panel);
	lv_obj_set_size(view->dtg_btn, CLOCK_UI_TZ_DD_WIDTH_PX, CLOCK_UI_DTG_BTN_HEIGHT_PX);
	lv_obj_set_style_bg_color(view->dtg_btn, lv_color_hex(CLOCK_UI_COLOR_BG), LV_PART_MAIN);
	lv_obj_set_style_bg_opa(view->dtg_btn, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_set_style_border_color(view->dtg_btn, lv_color_hex(CLOCK_UI_COLOR_BORDER),
				      LV_PART_MAIN);
	lv_obj_set_style_border_width(view->dtg_btn, CLOCK_UI_CARD_BORDER_PX, LV_PART_MAIN);
	lv_obj_set_style_radius(view->dtg_btn, CLOCK_UI_TZ_DD_RADIUS_PX, LV_PART_MAIN);
	lv_obj_set_style_shadow_width(view->dtg_btn, 0, LV_PART_MAIN);
	lv_obj_set_style_bg_color(view->dtg_btn, lv_color_hex(CLOCK_UI_COLOR_CARD),
				  (lv_style_selector_t)LV_PART_MAIN |
				  (lv_style_selector_t)LV_STATE_PRESSED);
	lv_obj_set_style_border_color(view->dtg_btn, lv_color_hex(CLOCK_UI_COLOR_TEXT_ACCENT),
				      (lv_style_selector_t)LV_PART_MAIN |
				      (lv_style_selector_t)LV_STATE_PRESSED);
	lv_obj_align(view->dtg_btn, LV_ALIGN_BOTTOM_RIGHT,
		     CLOCK_UI_TZ_DD_X_OFFSET_PX, CLOCK_UI_DTG_BTN_Y_OFFSET_PX);
	lv_obj_add_event_cb(view->dtg_btn, dtg_btn_event_cb, LV_EVENT_CLICKED, view);

	view->dtg_btn_label = lv_label_create(view->dtg_btn);
	lv_obj_set_style_text_font(view->dtg_btn_label, &lv_font_montserrat_16, LV_PART_MAIN);
	lv_obj_set_style_text_color(view->dtg_btn_label,
				    lv_color_hex(CLOCK_UI_COLOR_TEXT_PRIMARY), LV_PART_MAIN);
	lv_label_set_text(view->dtg_btn_label, dtg_format_button_text(view->dtg_format));
	lv_obj_center(view->dtg_btn_label);

	view->date_label = lv_label_create(view->clock_panel);
	lv_obj_set_style_text_font(view->date_label, &lv_font_montserrat_24, LV_PART_MAIN);
	lv_obj_set_style_text_color(view->date_label,
				    lv_color_hex(CLOCK_UI_COLOR_TEXT_SECONDARY), LV_PART_MAIN);
	lv_obj_set_width(view->date_label, CLOCK_UI_DATE_WIDTH_PX);
	lv_label_set_long_mode(view->date_label, LV_LABEL_LONG_MODE_DOTS);
	lv_label_set_text(view->date_label, "Waiting for NTP sync...");
	lv_obj_align(view->date_label, LV_ALIGN_BOTTOM_LEFT,
		     CLOCK_UI_TIME_X_OFFSET_PX, CLOCK_UI_DATE_Y_OFFSET_PX);

	/* Footer network & NTP diagnostics panel */
	view->info_panel = lv_obj_create(view->screen);
	style_card_panel(view->info_panel, CLOCK_UI_CARD_WIDTH_PX,
			 CLOCK_UI_INFO_HEIGHT_PX, CLOCK_UI_INFO_Y_OFFSET_PX);

	view->ip_label = lv_label_create(view->info_panel);
	lv_obj_set_style_text_font(view->ip_label, &lv_font_montserrat_16, LV_PART_MAIN);
	lv_obj_set_style_text_color(view->ip_label,
				    lv_color_hex(CLOCK_UI_COLOR_TEXT_SECONDARY), LV_PART_MAIN);
	lv_label_set_text(view->ip_label, "DHCPv4: Acquiring IPv4 lease...");
	lv_obj_align(view->ip_label, LV_ALIGN_TOP_LEFT, 0, 0);

	view->ntp_srv_label = lv_label_create(view->info_panel);
	lv_obj_set_style_text_font(view->ntp_srv_label, &lv_font_montserrat_16, LV_PART_MAIN);
	lv_obj_set_style_text_color(view->ntp_srv_label,
				    lv_color_hex(CLOCK_UI_COLOR_TEXT_SECONDARY), LV_PART_MAIN);
	lv_label_set_text(view->ntp_srv_label, "NTP: Not queried");
	lv_obj_align(view->ntp_srv_label, LV_ALIGN_TOP_LEFT, 0, CLOCK_UI_INFO_ROW_STEP_PX);

	view->metrics_label = lv_label_create(view->info_panel);
	lv_obj_set_style_text_font(view->metrics_label, &lv_font_montserrat_16, LV_PART_MAIN);
	lv_obj_set_style_text_color(view->metrics_label,
				    lv_color_hex(CLOCK_UI_COLOR_TEXT_SECONDARY), LV_PART_MAIN);
	lv_label_set_text(view->metrics_label, "Stratum: --   Delay: -- ms   Disp: -- ms");
	lv_obj_align(view->metrics_label, LV_ALIGN_TOP_LEFT, 0, 2 * CLOCK_UI_INFO_ROW_STEP_PX);
}

void clock_ui_verbose_render(struct clock_ui_verbose_view *view,
			     const struct clock_ui_state *state,
			     int8_t utc_offset_hours,
			     enum clock_ui_dtg_format dtg_format)
{
	char time_buf[CLOCK_UI_TIME_BUF_LEN];
	char date_buf[CLOCK_UI_DATE_BUF_LEN];
	char ip_buf[CLOCK_UI_INFO_BUF_LEN];
	char srv_buf[CLOCK_UI_INFO_BUF_LEN];
	char metrics_buf[CLOCK_UI_INFO_BUF_LEN];
	const char *badge_text;
	uint32_t badge_colour;

	if ((view == NULL) || (state == NULL)) {
		return;
	}

	if ((utc_offset_hours >= CLOCK_UI_TZ_MIN_HOURS) &&
	    (utc_offset_hours <= CLOCK_UI_TZ_MAX_HOURS) &&
	    (view->tz_dropdown != NULL)) {
		uint32_t expected_idx = (uint32_t)(utc_offset_hours - CLOCK_UI_TZ_MIN_HOURS);

		if (lv_dropdown_get_selected(view->tz_dropdown) != expected_idx) {
			lv_dropdown_set_selected(view->tz_dropdown, expected_idx);
		}
	}

	view->dtg_format = dtg_format;
	clock_ui_update_label(view->dtg_btn_label, dtg_format_button_text(dtg_format));

	clock_ui_format_time_and_date(state, utc_offset_hours,
				      time_buf, sizeof(time_buf),
				      date_buf, sizeof(date_buf), false);

	if (!state->link_up) {
		badge_text = "LINK DOWN";
		snprintf(ip_buf, sizeof(ip_buf), "Ethernet: Link down");
	} else {
		if (state->ntp_synced) {
			badge_text = ntp_sync_status(state->stratum);
		} else if (state->dhcp_bound) {
			badge_text = "WAIT NTP";
		} else {
			badge_text = "WAIT DHCP";
		}

		if (state->dhcp_bound) {
			snprintf(ip_buf, sizeof(ip_buf), "IP: %s   GW: %s",
				 state->ipv4_addr, state->gateway_addr);
		} else {
			snprintf(ip_buf, sizeof(ip_buf), "DHCPv4: Acquiring IPv4 lease...");
		}
	}

	if (state->ntp_resolved_ip[0] != '\0') {
		snprintf(srv_buf, sizeof(srv_buf), "NTP: %s (%s)",
			 state->ntp_server, state->ntp_resolved_ip);
	} else {
		snprintf(srv_buf, sizeof(srv_buf), "NTP: %s", state->ntp_server);
	}

	if (state->ntp_synced) {
		uint32_t delay_ms = state->root_delay_us / CLOCK_UI_USEC_PER_MSEC;
		uint32_t delay_frac = (state->root_delay_us % CLOCK_UI_USEC_PER_MSEC) /
				      CLOCK_UI_USEC_CENTI_DIV;
		uint32_t disp_ms = state->root_dispersion_us / CLOCK_UI_USEC_PER_MSEC;
		uint32_t disp_frac = (state->root_dispersion_us % CLOCK_UI_USEC_PER_MSEC) /
				     CLOCK_UI_USEC_CENTI_DIV;

		snprintf(metrics_buf, sizeof(metrics_buf),
			 "Stratum: %u   Delay: %u.%02u ms   Disp: %u.%02u ms",
			 (unsigned int)state->stratum,
			 (unsigned int)delay_ms, (unsigned int)delay_frac,
			 (unsigned int)disp_ms, (unsigned int)disp_frac);
	} else {
		snprintf(metrics_buf, sizeof(metrics_buf),
			 "Stratum: --   Delay: -- ms   Disp: -- ms");
	}

	badge_colour = select_status_colour(state);

	clock_ui_update_label(view->sync_badge_label, badge_text);
	if (!lv_color_eq(lv_obj_get_style_text_color(view->sync_badge_label, LV_PART_MAIN),
			 lv_color_hex(badge_colour))) {
		lv_obj_set_style_text_color(view->sync_badge_label,
					    lv_color_hex(badge_colour), LV_PART_MAIN);
	}
	clock_ui_update_label(view->time_label, time_buf);
	clock_ui_update_label(view->date_label, date_buf);
	clock_ui_update_label(view->ip_label, ip_buf);
	clock_ui_update_label(view->ntp_srv_label, srv_buf);
	clock_ui_update_label(view->metrics_label, metrics_buf);
}
