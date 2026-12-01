/*
 * Copyright 2026 Jan-Willem Smaal <usenet@gispen.org>
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file clock_ui_large.h
 * @author Jan-Willem Smaal <usenet@gispen.org>
 * @date 2026-12-01
 * @brief Large full-screen clock view module for the SNTP clock display.
 */

#ifndef CLOCK_UI_LARGE_H_
#define CLOCK_UI_LARGE_H_

#include <stdint.h>
#include <lvgl.h>

struct clock_ui_state;

/**
 * @brief Callback invoked when the user taps the large clock screen.
 *
 * @param user_data Opaque pointer registered at view creation.
 */
typedef void (*clock_ui_large_tap_cb_t)(void *user_data);

/**
 * @brief Encapsulated LVGL widget pointers and interaction state for the large clock screen.
 */
struct clock_ui_large_view {
	lv_obj_t *screen;
	lv_obj_t *time_label;
	lv_obj_t *subsec_arc;
	lv_obj_t *date_label;
	clock_ui_large_tap_cb_t tap_cb;
	void *tap_user_data;
};

/**
 * @brief Construct the large clock screen widgets.
 *
 * Caller must hold the LVGL lock.
 *
 * @param view Pointer to the large view structure.
 * @param tap_cb Callback invoked when the screen is tapped, or NULL.
 * @param tap_user_data Opaque pointer passed to @p tap_cb.
 */
void clock_ui_large_create(struct clock_ui_large_view *view,
			   clock_ui_large_tap_cb_t tap_cb,
			   void *tap_user_data);

/**
 * @brief Update the large clock screen widgets from the current clock state.
 *
 * Caller must hold the LVGL lock.
 *
 * @param view Pointer to the large view structure.
 * @param state Pointer to the current clock state snapshot.
 * @param utc_offset_hours Selected signed whole-hour offset from UTC (-12..+14).
 */
void clock_ui_large_render(struct clock_ui_large_view *view,
			   const struct clock_ui_state *state,
			   int8_t utc_offset_hours);

#endif /* CLOCK_UI_LARGE_H_ */
