/*
 * Copyright 2026 Jan-Willem Smaal <usenet@gispen.org>
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file clock_ui_verbose.h
 * @author Jan-Willem Smaal <usenet@gispen.org>
 * @date 2026-12-01
 * @brief Verbose dashboard screen module for the SNTP clock display.
 */

#ifndef CLOCK_UI_VERBOSE_H_
#define CLOCK_UI_VERBOSE_H_

#include <stdbool.h>
#include <stdint.h>
#include <lvgl.h>

#include "clock_ui_common.h"

struct clock_ui_state;

/**
 * @brief Callback invoked when the user taps the screen background.
 *
 * @param user_data Opaque pointer registered at view creation.
 */
typedef void (*clock_ui_verbose_tap_cb_t)(void *user_data);

/**
 * @brief Callback invoked when the user selects a new UTC offset.
 *
 * @param offset_hours Selected signed whole-hour offset from UTC (-12..+14).
 * @param user_data Opaque pointer registered at view creation.
 */
typedef void (*clock_ui_verbose_tz_cb_t)(int8_t offset_hours, void *user_data);

/**
 * @brief Callback invoked when the user toggles the military DTG digit format.
 *
 * @param dtg_format Selected DTG digit precision (6-digit or 8-digit).
 * @param user_data Opaque pointer registered at view creation.
 */
typedef void (*clock_ui_verbose_dtg_cb_t)(enum clock_ui_dtg_format dtg_format,
					  void *user_data);

/**
 * @brief Encapsulated LVGL widget pointers and interaction state for the verbose screen.
 */
struct clock_ui_verbose_view {
	lv_obj_t *screen;
	lv_obj_t *header_panel;
	lv_obj_t *title_label;
	lv_obj_t *sync_badge_label;
	lv_obj_t *clock_panel;
	lv_obj_t *time_label;
	lv_obj_t *tz_dropdown;
	lv_obj_t *dtg_btn;
	lv_obj_t *dtg_btn_label;
	lv_obj_t *date_label;
	lv_obj_t *info_panel;
	lv_obj_t *ip_label;
	lv_obj_t *ntp_srv_label;
	lv_obj_t *metrics_label;
	enum clock_ui_dtg_format dtg_format;
	bool suppress_next_click;
	clock_ui_verbose_tap_cb_t tap_cb;
	void *tap_user_data;
	clock_ui_verbose_tz_cb_t tz_cb;
	void *tz_user_data;
	clock_ui_verbose_dtg_cb_t dtg_cb;
	void *dtg_user_data;
};

/**
 * @brief Construct the verbose clock screen widgets on the active LVGL screen.
 *
 * Caller must hold the LVGL lock.
 *
 * @param view Pointer to the verbose view structure.
 * @param initial_utc_offset Initial whole-hour UTC offset for the timezone dropdown (-12..+14).
 * @param initial_dtg_format Initial military DTG digit format (6-digit or 8-digit).
 * @param tap_cb Callback invoked when the screen is tapped, or NULL.
 * @param tap_user_data Opaque pointer passed to @p tap_cb.
 * @param tz_cb Callback invoked when the timezone dropdown changes, or NULL.
 * @param tz_user_data Opaque pointer passed to @p tz_cb.
 * @param dtg_cb Callback invoked when the DTG format button is toggled, or NULL.
 * @param dtg_user_data Opaque pointer passed to @p dtg_cb.
 */
void clock_ui_verbose_create(struct clock_ui_verbose_view *view,
			     int8_t initial_utc_offset,
			     enum clock_ui_dtg_format initial_dtg_format,
			     clock_ui_verbose_tap_cb_t tap_cb,
			     void *tap_user_data,
			     clock_ui_verbose_tz_cb_t tz_cb,
			     void *tz_user_data,
			     clock_ui_verbose_dtg_cb_t dtg_cb,
			     void *dtg_user_data);

/**
 * @brief Update the verbose screen widgets from the current clock state.
 *
 * Caller must hold the LVGL lock.
 *
 * @param view Pointer to the verbose view structure.
 * @param state Pointer to the current clock state snapshot.
 * @param utc_offset_hours Selected signed whole-hour offset from UTC (-12..+14).
 * @param dtg_format Active military DTG digit format (6-digit or 8-digit).
 */
void clock_ui_verbose_render(struct clock_ui_verbose_view *view,
			     const struct clock_ui_state *state,
			     int8_t utc_offset_hours,
			     enum clock_ui_dtg_format dtg_format);

#endif /* CLOCK_UI_VERBOSE_H_ */
