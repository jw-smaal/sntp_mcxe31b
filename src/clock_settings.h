/*
 * Copyright 2026 Jan-Willem Smaal <usenet@gispen.org>
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file clock_settings.h
 * @author Jan-Willem Smaal <usenet@gispen.org>
 * @date 2026-12-01
 * @brief Non-volatile persistence for clock user preferences via Zephyr Settings and ZMS.
 */

#ifndef CLOCK_SETTINGS_H_
#define CLOCK_SETTINGS_H_

#include <stdbool.h>
#include <stdint.h>
#include <zephyr/kernel.h>

#include "clock_ui_common.h"

/** @brief Settings key used to persist the signed whole-hour UTC offset. */
#define CLOCK_SETTINGS_KEY_UTC_OFFSET	"clock/utc_offset"

/** @brief Settings key used to persist the military DTG digit format (6 or 8). */
#define CLOCK_SETTINGS_KEY_DTG_FORMAT	"clock/dtg_format"

/**
 * @brief Encapsulated context for asynchronous clock settings persistence.
 */
struct clock_settings_ctx {
	struct k_mutex lock;
	struct k_work save_work;
	int8_t pending_utc_offset;
	uint8_t pending_dtg_format;
	bool tz_dirty;
	bool dtg_dirty;
	bool initialized;
};

/**
 * @brief Initialise the Settings/ZMS subsystem and load persisted clock preferences.
 *
 * @param ctx Pointer to the settings context structure.
 * @param utc_offset_out Destination for the loaded whole-hour UTC offset
 *                       (defaults to CLOCK_UI_TZ_DEFAULT_HOURS when absent or invalid).
 * @param dtg_format_out Destination for the loaded DTG digit format
 *                       (defaults to CLOCK_UI_DTG_FMT_DEFAULT when absent or invalid).
 * @return 0 on success, or a negative errno code on failure.
 */
int clock_settings_init(struct clock_settings_ctx *ctx,
			int8_t *utc_offset_out,
			enum clock_ui_dtg_format *dtg_format_out);

/**
 * @brief Queue an asynchronous save of the whole-hour UTC timezone offset.
 *
 * @param ctx Pointer to the initialised settings context structure.
 * @param utc_offset_hours Signed whole-hour offset from UTC (-12..+14).
 * @return 0 on success, or a negative errno code on failure.
 */
int clock_settings_save_tz_async(struct clock_settings_ctx *ctx,
				 int8_t utc_offset_hours);

/**
 * @brief Queue an asynchronous save of the military DTG digit format.
 *
 * @param ctx Pointer to the initialised settings context structure.
 * @param dtg_format Selected DTG digit precision (6-digit or 8-digit).
 * @return 0 on success, or a negative errno code on failure.
 */
int clock_settings_save_dtg_async(struct clock_settings_ctx *ctx,
				  enum clock_ui_dtg_format dtg_format);

#endif /* CLOCK_SETTINGS_H_ */
