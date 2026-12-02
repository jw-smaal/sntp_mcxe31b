/*
 * Copyright 2026 Jan-Willem Smaal <usenet@gispen.org>
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file clock_ui_dtg.h
 * @author Jan-Willem Smaal <usenet@gispen.org>
 * @date 2026-12-02
 * @brief Military Date-Time Group (DTG) Zulu clock view module.
 */

#ifndef CLOCK_UI_DTG_H_
#define CLOCK_UI_DTG_H_

#include <stdint.h>
#include <lvgl.h>

#include "clock_ui_common.h"

struct clock_ui_state;

/**
 * @brief Callback invoked when the user taps the military DTG clock screen.
 *
 * @param user_data Opaque pointer registered at view creation.
 */
typedef void (*clock_ui_dtg_tap_cb_t)(void *user_data);

/**
 * @brief Encapsulated LVGL widget pointers and interaction state for the DTG Zulu screen.
 */
struct clock_ui_dtg_view {
	lv_obj_t *screen;
	lv_obj_t *header_label;
	lv_obj_t *dtg_time_label;
	lv_obj_t *dtg_date_label;
	lv_obj_t *local_label;
	lv_obj_t *footer_label;
	lv_obj_t *subsec_dot;
	enum clock_ui_dtg_format active_format;
	clock_ui_dtg_tap_cb_t tap_cb;
	void *tap_user_data;
};

/**
 * @brief Construct the military Date-Time Group (Zulu) screen widgets.
 *
 * Caller must hold the LVGL lock.
 *
 * @param view Pointer to the DTG view structure.
 * @param initial_dtg_format Initial DTG digit precision (6-digit or 8-digit).
 * @param tap_cb Callback invoked when the screen is tapped, or NULL.
 * @param tap_user_data Opaque pointer passed to @p tap_cb.
 */
void clock_ui_dtg_create(struct clock_ui_dtg_view *view,
			 enum clock_ui_dtg_format initial_dtg_format,
			 clock_ui_dtg_tap_cb_t tap_cb,
			 void *tap_user_data);

/**
 * @brief Update the military Date-Time Group (Zulu) screen from the current clock state.
 *
 * Renders the primary DTG in pure UTC (Zulu) using @p dtg_format (6 or 8 digits),
 * and displays the local zone time adjusted by @p utc_offset_hours above the DOY footer.
 * Caller must hold the LVGL lock.
 *
 * @param view Pointer to the DTG view structure.
 * @param state Pointer to the current clock state snapshot.
 * @param utc_offset_hours Selected signed whole-hour local offset from UTC (-12..+14).
 * @param dtg_format Selected DTG digit precision (6-digit or 8-digit).
 */
void clock_ui_dtg_render(struct clock_ui_dtg_view *view,
			 const struct clock_ui_state *state,
			 int8_t utc_offset_hours,
			 enum clock_ui_dtg_format dtg_format);

#endif /* CLOCK_UI_DTG_H_ */
