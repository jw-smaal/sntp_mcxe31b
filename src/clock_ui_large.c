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
#define CLOCK_UI_LARGE_TIME_WIDTH_PX	216

/** @brief Transform scale factor for the large clock time label (256 = 1.0x). */
#define CLOCK_UI_LARGE_TIME_SCALE	448

/** @brief Transform pivot percentage to scale around the widget centre. */
#define CLOCK_UI_TRANSFORM_PIVOT_PCT	50

/** @brief Horizontal offset of the large clock time label from screen centre in pixels. */
#define CLOCK_UI_LARGE_TIME_X_OFFSET_PX	-25

/** @brief Vertical offset of the large clock time label from screen centre in pixels. */
#define CLOCK_UI_LARGE_TIME_Y_OFFSET_PX	-30

/** @brief Diameter of the sub-second circular ticker on the large clock screen in pixels. */
#define CLOCK_UI_LARGE_ARC_SIZE_PX	36

/** @brief Ring stroke width of the sub-second circular ticker in pixels. */
#define CLOCK_UI_LARGE_ARC_WIDTH_PX	5

/** @brief Horizontal offset of the sub-second circular ticker from screen centre in pixels. */
#define CLOCK_UI_LARGE_ARC_X_OFFSET_PX	196

/** @brief Vertical offset of the sub-second circular ticker from screen centre in pixels. */
#define CLOCK_UI_LARGE_ARC_Y_OFFSET_PX	-30

/** @brief Arc rotation in degrees so 0 starts at 12 o'clock and sweeps clockwise. */
#define CLOCK_UI_LARGE_ARC_ROTATION_DEG	270

/** @brief Background arc start angle in degrees. */
#define CLOCK_UI_LARGE_ARC_BG_START_DEG	0

/** @brief Background arc end angle in degrees (full circle). */
#define CLOCK_UI_LARGE_ARC_BG_END_DEG	360

/** @brief Minimum value for the sub-second circular ticker (t = 0.0 s). */
#define CLOCK_UI_ARC_MIN_VAL		0

/** @brief Maximum value for the sub-second circular ticker (t = 1.0 s full revolution). */
#define CLOCK_UI_ARC_MAX_VAL		10

/** @brief Vertical offset of the large clock date label from screen centre in pixels. */
#define CLOCK_UI_LARGE_DATE_Y_OFFSET_PX	56

/** @brief Pure black background colour for the large clock screen (24-bit hex RGB). */
#define CLOCK_UI_COLOR_LARGE_BG		0x000000U

/** @brief Neutral dark-grey track colour for the sub-second circular ticker. */
#define CLOCK_UI_COLOR_LARGE_ARC_TRACK	0x222222U

static void large_screen_click_cb(lv_event_t *e)
{
	struct clock_ui_large_view *view =
		(struct clock_ui_large_view *)lv_event_get_user_data(e);

	if ((view != NULL) && (view->tap_cb != NULL)) {
		view->tap_cb(view->tap_user_data);
	}
}

static void style_subsec_arc(lv_obj_t *arc)
{
	lv_obj_set_size(arc, CLOCK_UI_LARGE_ARC_SIZE_PX, CLOCK_UI_LARGE_ARC_SIZE_PX);
	lv_arc_set_rotation(arc, CLOCK_UI_LARGE_ARC_ROTATION_DEG);
	lv_arc_set_bg_angles(arc, CLOCK_UI_LARGE_ARC_BG_START_DEG,
			     CLOCK_UI_LARGE_ARC_BG_END_DEG);
	lv_arc_set_mode(arc, LV_ARC_MODE_NORMAL);
	lv_arc_set_range(arc, CLOCK_UI_ARC_MIN_VAL, CLOCK_UI_ARC_MAX_VAL);
	lv_arc_set_value(arc, CLOCK_UI_ARC_MIN_VAL);

	lv_obj_remove_style(arc, NULL, LV_PART_KNOB);
	lv_obj_set_style_arc_color(arc, lv_color_hex(CLOCK_UI_COLOR_LARGE_ARC_TRACK),
				   LV_PART_MAIN);
	lv_obj_set_style_arc_width(arc, CLOCK_UI_LARGE_ARC_WIDTH_PX, LV_PART_MAIN);
	lv_obj_set_style_arc_opa(arc, LV_OPA_COVER, LV_PART_MAIN);

	lv_obj_set_style_arc_color(arc, lv_color_hex(CLOCK_UI_COLOR_TEXT_ACCENT),
				   LV_PART_INDICATOR);
	lv_obj_set_style_arc_width(arc, CLOCK_UI_LARGE_ARC_WIDTH_PX, LV_PART_INDICATOR);
	lv_obj_set_style_arc_opa(arc, LV_OPA_COVER, LV_PART_INDICATOR);
	lv_obj_set_style_arc_rounded(arc, false, LV_PART_INDICATOR);

	lv_obj_set_clickable(arc, false);
}

static void update_arc(lv_obj_t *arc, int32_t value)
{
	if (arc == NULL) {
		return;
	}

	if (lv_arc_get_value(arc) != value) {
		lv_arc_set_value(arc, value);
	}
}

static int32_t compute_subsec_arc_value(const struct clock_ui_state *state)
{
	int32_t val;

	if ((state == NULL) || (!state->ntp_synced)) {
		return CLOCK_UI_ARC_MIN_VAL;
	}

	val = (int32_t)state->tenths;
	if (val > CLOCK_UI_ARC_MAX_VAL) {
		val = CLOCK_UI_ARC_MAX_VAL;
	}

	return val;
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
	lv_obj_align(view->time_label, LV_ALIGN_CENTER,
		     CLOCK_UI_LARGE_TIME_X_OFFSET_PX,
		     CLOCK_UI_LARGE_TIME_Y_OFFSET_PX);

	view->subsec_arc = lv_arc_create(view->screen);
	style_subsec_arc(view->subsec_arc);
	lv_obj_align(view->subsec_arc, LV_ALIGN_CENTER,
		     CLOCK_UI_LARGE_ARC_X_OFFSET_PX,
		     CLOCK_UI_LARGE_ARC_Y_OFFSET_PX);

	view->date_label = lv_label_create(view->screen);
	lv_obj_set_style_text_font(view->date_label, &lv_font_montserrat_24, LV_PART_MAIN);
	lv_obj_set_style_text_color(view->date_label,
				    lv_color_hex(CLOCK_UI_COLOR_TEXT_SECONDARY), LV_PART_MAIN);
	lv_obj_set_clickable(view->date_label, false);
	lv_label_set_text(view->date_label, "Waiting for NTP sync...");
	lv_obj_align(view->date_label, LV_ALIGN_CENTER, 0,
		     CLOCK_UI_LARGE_DATE_Y_OFFSET_PX);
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
	update_arc(view->subsec_arc, compute_subsec_arc_value(state));
	clock_ui_update_label(view->date_label, date_buf);
}
