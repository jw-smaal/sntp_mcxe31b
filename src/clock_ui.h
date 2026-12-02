/*
 * Copyright 2026 Jan-Willem Smaal <usenet@gispen.org>
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file clock_ui.h
 * @author Jan-Willem Smaal <usenet@gispen.org>
 * @date 2026-12-01
 * @brief Public LVGL user interface controller for the SNTP clock display.
 */

#ifndef CLOCK_UI_H_
#define CLOCK_UI_H_

#include <stdbool.h>
#include <stdint.h>
#include <zephyr/device.h>

#include "clock_ui_dtg.h"
#include "clock_ui_large.h"
#include "clock_ui_verbose.h"
#include "ntp.h"

/** @brief Maximum length of the configured NTP server hostname buffer. */
#define CLOCK_UI_SERVER_NAME_MAX_LEN	64U

/** @brief Default sleep interval in milliseconds when LVGL runs on a workqueue. */
#define CLOCK_UI_WORKQUEUE_SLEEP_MS	10U

/**
 * @brief Snapshot of clock and network state passed to the UI renderer.
 */
struct clock_ui_state {
	bool link_up;
	bool dhcp_bound;
	bool ntp_synced;
	uint64_t unix_seconds;
	uint16_t subsec_ms;
	uint8_t stratum;
	int8_t precision;
	uint32_t root_delay_us;
	uint32_t root_dispersion_us;
	char ipv4_addr[NTP_IPV4_STR_MAX_LEN];
	char gateway_addr[NTP_IPV4_STR_MAX_LEN];
	char ntp_server[CLOCK_UI_SERVER_NAME_MAX_LEN];
	char ntp_resolved_ip[NTP_IPV4_STR_MAX_LEN];
};

/**
 * @brief Active display view mode for the SNTP clock user interface.
 */
enum clock_ui_mode {
	CLOCK_UI_MODE_VERBOSE = 0,
	CLOCK_UI_MODE_LARGE,
	CLOCK_UI_MODE_DTG
};

/**
 * @brief Callback invoked when the user changes the UTC timezone offset in the UI.
 *
 * @param offset_hours Selected signed whole-hour offset from UTC (-12..+14).
 * @param user_data Opaque pointer registered with clock_ui_init().
 */
typedef void (*clock_ui_tz_changed_cb_t)(int8_t offset_hours, void *user_data);

/**
 * @brief Callback invoked when the user changes the military DTG digit format in the UI.
 *
 * @param dtg_format Selected DTG digit precision (6-digit or 8-digit).
 * @param user_data Opaque pointer registered with clock_ui_init().
 */
typedef void (*clock_ui_dtg_changed_cb_t)(enum clock_ui_dtg_format dtg_format,
					  void *user_data);

/**
 * @brief Encapsulated LVGL controller context for the SNTP clock display.
 */
struct clock_ui_ctx {
	const struct device *display_dev;
	enum clock_ui_mode mode;
	int8_t utc_offset_hours;
	enum clock_ui_dtg_format dtg_format;
	bool has_state;
	struct clock_ui_state last_state;
	struct clock_ui_verbose_view verbose_view;
	struct clock_ui_large_view large_view;
	struct clock_ui_dtg_view dtg_view;
	clock_ui_tz_changed_cb_t tz_changed_cb;
	void *tz_changed_user_data;
	clock_ui_dtg_changed_cb_t dtg_changed_cb;
	void *dtg_changed_user_data;
};

/**
 * @brief Initialise the display hardware and construct all LVGL clock views.
 *
 * @param ctx Pointer to the UI context structure.
 * @param initial_utc_offset Initial signed whole-hour UTC offset (-12..+14).
 * @param initial_dtg_format Initial military DTG digit format (6-digit or 8-digit).
 * @param tz_cb Optional callback invoked whenever the user changes the timezone, or NULL.
 * @param tz_user_data Opaque pointer passed to @p tz_cb.
 * @param dtg_cb Optional callback invoked whenever the user changes the DTG format, or NULL.
 * @param dtg_user_data Opaque pointer passed to @p dtg_cb.
 * @return 0 on success, or a negative errno code on failure.
 */
int clock_ui_init(struct clock_ui_ctx *ctx,
		  int8_t initial_utc_offset,
		  enum clock_ui_dtg_format initial_dtg_format,
		  clock_ui_tz_changed_cb_t tz_cb,
		  void *tz_user_data,
		  clock_ui_dtg_changed_cb_t dtg_cb,
		  void *dtg_user_data);

/**
 * @brief Update the active clock view from the current application state snapshot.
 *
 * @param ctx Pointer to the UI context structure.
 * @param state Pointer to the current state snapshot.
 */
void clock_ui_update(struct clock_ui_ctx *ctx,
		     const struct clock_ui_state *state);

/**
 * @brief Run one iteration of the LVGL timer handler under lock.
 *
 * @return Time in milliseconds until the next LVGL timer expiry.
 */
uint32_t clock_ui_process(void);

#endif /* CLOCK_UI_H_ */
