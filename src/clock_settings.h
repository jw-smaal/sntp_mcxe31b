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

/** @brief Settings key used to persist the signed whole-hour UTC offset. */
#define CLOCK_SETTINGS_KEY_UTC_OFFSET	"clock/utc_offset"

/**
 * @brief Encapsulated context for asynchronous clock settings persistence.
 */
struct clock_settings_ctx {
	struct k_mutex lock;
	struct k_work save_work;
	int8_t pending_utc_offset;
	bool initialized;
};

/**
 * @brief Initialise the Settings/ZMS subsystem and load the saved UTC offset.
 *
 * @param ctx Pointer to the settings context structure.
 * @param utc_offset_out Destination for the loaded whole-hour UTC offset
 *                       (defaults to CLOCK_UI_TZ_DEFAULT_HOURS when absent or invalid).
 * @return 0 on success, or a negative errno code on failure.
 */
int clock_settings_init(struct clock_settings_ctx *ctx, int8_t *utc_offset_out);

/**
 * @brief Queue an asynchronous save of the whole-hour UTC timezone offset.
 *
 * @param ctx Pointer to the initialised settings context structure.
 * @param utc_offset_hours Signed whole-hour offset from UTC (-12..+14).
 * @return 0 on success, or a negative errno code on failure.
 */
int clock_settings_save_tz_async(struct clock_settings_ctx *ctx,
				 int8_t utc_offset_hours);

#endif /* CLOCK_SETTINGS_H_ */
