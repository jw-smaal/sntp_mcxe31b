/*
 * Copyright 2026 Jan-Willem Smaal <usenet@gispen.org>
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file clock_ui_large.c
 * @author Jan-Willem Smaal <usenet@gispen.org>
 * @date 2026-12-01
 * @brief Large full-screen clock construction and rendering routines.
 */

#include <stddef.h>
#include <stdint.h>
#include <lvgl.h>

#include "clock_ui.h"
#include "clock_ui_common.h"
#include "clock_ui_large.h"

/** @brief Unscaled fixed width of the large clock time label in pixels. */
#define CLOCK_UI_LARGE_TIME_WIDTH_PX	220

/** @brief Transform scale factor for the large clock time label (256 = 1.0x). */
#define CLOCK_UI_LARGE_TIME_SCALE	544

/** @brief Transform pivot percentage to scale around the widget centre. */
#define CLOCK_UI_TRANSFORM_PIVOT_PCT	50

/** @brief Vertical offset of the large clock time label from screen centre in pixels. */
#define CLOCK_UI_LARGE_TIME_Y_OFFSET_PX	-28

/** @brief Vertical offset of the large clock date label from screen centre in pixels. */
#define CLOCK_UI_LARGE_DATE_Y_OFFSET_PX	66

/** @brief Pure black background colour for the large clock screen (24-bit hex RGB). */
#define CLOCK_UI_COLOR_LARGE_BG		0x000000U

static void large_screen_click_cb(lv_event_t *e)
{
	struct clock_ui_large_view *view =
		(struct clock_ui_large_view *)lv_event_get_user_data(e);

	if ((view != NULL) && (view->tap_cb != NULL)) {
		view->tap_cb(view->tap_user_data);
	}
}

void clock_ui_large_create(struct clock_ui_large_view *view,
			   clock_ui_large_tap_cb_t tap_cb,
			   void *tap_user_data)
{
	if (view == NULL) {
		return;
	}

	view->tap_cb = tap_cb;
	view->tap_user_data = tap_user_data;

	/* Large clock screen (no status header or diagnostics footer) */
	view->screen = lv_obj_create(NULL);
	lv_obj_set_style_bg_color(view->screen,
				  lv_color_hex(CLOCK_UI_COLOR_LARGE_BG), LV_PART_MAIN);
	lv_obj_set_style_bg_opa(view->screen, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_set_scrollable(view->screen, false);
	lv_obj_add_event_cb(view->screen, large_screen_click_cb, LV_EVENT_CLICKED, view);

	view->time_label = lv_label_create(view->screen);
	lv_obj_set_style_text_font(view->time_label, &lv_font_montserrat_48, LV_PART_MAIN);
	lv_obj_set_style_text_color(view->time_label,
				    lv_color_hex(CLOCK_UI_COLOR_TEXT_PRIMARY), LV_PART_MAIN);
	lv_obj_set_style_text_align(view->time_label, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN);
	lv_obj_set_width(view->time_label, CLOCK_UI_LARGE_TIME_WIDTH_PX);
	lv_obj_set_style_transform_pivot_x(view->time_label,
					   LV_PCT(CLOCK_UI_TRANSFORM_PIVOT_PCT), LV_PART_MAIN);
	lv_obj_set_style_transform_pivot_y(view->time_label,
					   LV_PCT(CLOCK_UI_TRANSFORM_PIVOT_PCT), LV_PART_MAIN);
	lv_obj_set_style_transform_scale(view->time_label,
					 CLOCK_UI_LARGE_TIME_SCALE, LV_PART_MAIN);
	lv_obj_set_clickable(view->time_label, false);
	lv_label_set_text(view->time_label, "--:--:--");
	lv_obj_align(view->time_label, LV_ALIGN_CENTER, 0,
		     CLOCK_UI_LARGE_TIME_Y_OFFSET_PX);

	view->date_label = lv_label_create(view->screen);
	lv_obj_set_style_text_font(view->date_label, &lv_font_montserrat_24, LV_PART_MAIN);
	lv_obj_set_style_text_color(view->date_label,
				    lv_color_hex(CLOCK_UI_COLOR_TEXT_SECONDARY), LV_PART_MAIN);
	lv_obj_set_clickable(view->date_label, false);
	lv_label_set_text(view->date_label, "Waiting for NTP sync...");
	lv_obj_align(view->date_label, LV_ALIGN_CENTER, 0,
		     CLOCK_UI_LARGE_DATE_Y_OFFSET_PX);

	view->subsec_dot = clock_ui_subsec_dot_create(view->screen,
						      CLOCK_UI_COLOR_TEXT_ACCENT);
}

void clock_ui_large_render(struct clock_ui_large_view *view,
			   const struct clock_ui_state *state,
			   int8_t utc_offset_hours)
{
	char time_buf[CLOCK_UI_TIME_BUF_LEN];
	char date_buf[CLOCK_UI_DATE_BUF_LEN];

	if ((view == NULL) || (state == NULL)) {
		return;
	}

	clock_ui_format_time_and_date(state, utc_offset_hours,
				      time_buf, sizeof(time_buf),
				      date_buf, sizeof(date_buf), true);

	clock_ui_update_label(view->time_label, time_buf);
	clock_ui_update_label(view->date_label, date_buf);
	clock_ui_subsec_dot_update(view->subsec_dot, state->ntp_synced, state->subsec_ms);
}
