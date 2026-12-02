/*
 * Copyright 2026 Jan-Willem Smaal <usenet@gispen.org>
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file main.c
 * @author Jan-Willem Smaal <usenet@gispen.org>
 * @date 2026-12-01
 * @brief Ethernet DHCPv4 and SNTP clock application for NXP FRDM-MCXE31B.
 */

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/net_core.h>
#include <zephyr/net/net_mgmt.h>
#include <zephyr/net/dhcpv4.h>
#include <zephyr/sys/util.h>

#include "clock_settings.h"
#include "clock_ui.h"
#include "clock_ui_common.h"
#include "ntp.h"

LOG_MODULE_REGISTER(app_sntp_clock, CONFIG_LOG_DEFAULT_LEVEL);

/** @brief RFC 2132 DHCPv4 Option 42 (Network Time Protocol Servers). */
#define APP_DHCP_OPTION_NTP_SERVER	42U

/** @brief Size in bytes of a single IPv4 address in DHCP Option 42 payload. */
#define APP_DHCP_IPV4_ADDR_BYTES	4U

/** @brief Stack size in bytes for the background NTP synchronisation thread. */
#define APP_NTP_THREAD_STACK_SIZE	4096U

/** @brief Priority of the background NTP synchronisation thread. */
#define APP_NTP_THREAD_PRIORITY		K_PRIO_PREEMPT(7)

/** @brief Retry interval in seconds after a failed NTP query. */
#define APP_NTP_RETRY_INTERVAL_SEC	5U

/** @brief Maximum LVGL loop sleep duration in milliseconds to ensure responsive UI updates. */
#define APP_UI_MAX_SLEEP_MS		100U

/** @brief Minimum LVGL loop sleep duration in milliseconds to avoid busy waiting. */
#define APP_UI_MIN_SLEEP_MS		1U

/** @brief Sub-second animation frame interval in milliseconds (25 Hz). */
#define APP_UI_SUBSEC_FRAME_MS		40ULL

/** @brief Event mask monitored for IPv4 DHCP address changes. */
#define APP_NET_MGMT_EVENT_MASK		(NET_EVENT_IPV4_ADDR_ADD | NET_EVENT_IPV4_ADDR_DEL)

/** @brief Event mask monitored for Ethernet link up/down transitions. */
#define APP_NET_IF_EVENT_MASK		(NET_EVENT_IF_UP | NET_EVENT_IF_DOWN)

/**
 * @brief Encapsulated application context shared between network callbacks,
 *        the NTP synchronisation thread, and the LVGL display loop.
 */
struct app_clock_ctx {
	struct k_mutex lock;
	struct k_sem sync_trigger_sem;
	struct net_mgmt_event_callback net_mgmt_cb;
	struct net_mgmt_event_callback net_if_cb;
	struct net_dhcpv4_option_callback dhcp_opt_cb;
	uint8_t dhcp_ntp_raw[APP_DHCP_IPV4_ADDR_BYTES];
	bool has_dhcp_ntp;
	char dhcp_ntp_ip[NTP_IPV4_STR_MAX_LEN];
	int64_t sync_uptime_ms;
	uint64_t sync_unix_ms;
	bool state_dirty;
	struct clock_ui_state ui_state;
	struct clock_ui_ctx ui_ctx;
	struct clock_settings_ctx settings_ctx;
	struct k_thread ntp_thread;
};

K_THREAD_STACK_DEFINE(app_ntp_thread_stack, APP_NTP_THREAD_STACK_SIZE);

static void start_dhcpv4_on_iface(struct net_if *iface, void *user_data)
{
	struct app_clock_ctx *ctx = (struct app_clock_ctx *)user_data;
	bool iface_up = net_if_is_up(iface);
	const char *link_state;

	if (iface_up) {
		link_state = "up";
	} else {
		link_state = "down";
	}

	k_mutex_lock(&ctx->lock, K_FOREVER);
	ctx->ui_state.link_up = iface_up;
	ctx->state_dirty = true;
	k_mutex_unlock(&ctx->lock);

	LOG_INF("Starting DHCPv4 on interface %s (index %d, link %s)",
		net_if_get_device(iface)->name, net_if_get_by_iface(iface),
		link_state);
	net_dhcpv4_start(iface);
}

static void dhcp_option_ntp_handler(struct net_dhcpv4_option_callback *cb,
				    size_t length,
				    enum net_dhcpv4_msg_type msg_type,
				    struct net_if *iface)
{
	struct app_clock_ctx *ctx = CONTAINER_OF(cb, struct app_clock_ctx, dhcp_opt_cb);
	char ip_buf[NTP_IPV4_STR_MAX_LEN];

	ARG_UNUSED(msg_type);
	ARG_UNUSED(iface);

	if (length < APP_DHCP_IPV4_ADDR_BYTES) {
		return;
	}

	if (net_addr_ntop(NET_AF_INET, cb->data, ip_buf, sizeof(ip_buf)) == NULL) {
		return;
	}

	k_mutex_lock(&ctx->lock, K_FOREVER);
	snprintf(ctx->dhcp_ntp_ip, sizeof(ctx->dhcp_ntp_ip), "%s", ip_buf);
	ctx->has_dhcp_ntp = true;
	snprintf(ctx->ui_state.ntp_server, sizeof(ctx->ui_state.ntp_server), "%s", ip_buf);
	ctx->state_dirty = true;
	k_mutex_unlock(&ctx->lock);

	LOG_INF("DHCPv4 Option 42 NTP server: %s", ip_buf);
}

static void net_if_event_handler(struct net_mgmt_event_callback *cb,
				 uint64_t mgmt_event,
				 struct net_if *iface)
{
	struct app_clock_ctx *ctx = CONTAINER_OF(cb, struct app_clock_ctx, net_if_cb);

	if (mgmt_event == NET_EVENT_IF_DOWN) {
		k_mutex_lock(&ctx->lock, K_FOREVER);
		ctx->ui_state.link_up = false;
		ctx->state_dirty = true;
		k_mutex_unlock(&ctx->lock);
		LOG_WRN("Ethernet link down on interface %d", net_if_get_by_iface(iface));
	} else if (mgmt_event == NET_EVENT_IF_UP) {
		k_mutex_lock(&ctx->lock, K_FOREVER);
		ctx->ui_state.link_up = true;
		ctx->state_dirty = true;
		k_mutex_unlock(&ctx->lock);
		LOG_INF("Ethernet link up on interface %d", net_if_get_by_iface(iface));
		k_sem_give(&ctx->sync_trigger_sem);
	}
}

static void net_ipv4_event_handler(struct net_mgmt_event_callback *cb,
				   uint64_t mgmt_event,
				   struct net_if *iface)
{
	struct app_clock_ctx *ctx = CONTAINER_OF(cb, struct app_clock_ctx, net_mgmt_cb);
	struct net_if_config *cfg = net_if_get_config(iface);
	char ip_buf[NTP_IPV4_STR_MAX_LEN];
	char gw_buf[NTP_IPV4_STR_MAX_LEN];
	int i;

	if (mgmt_event == NET_EVENT_IPV4_ADDR_DEL) {
		k_mutex_lock(&ctx->lock, K_FOREVER);
		ctx->ui_state.dhcp_bound = false;
		ctx->ui_state.ipv4_addr[0] = '\0';
		ctx->ui_state.gateway_addr[0] = '\0';
		ctx->state_dirty = true;
		k_mutex_unlock(&ctx->lock);
		LOG_WRN("IPv4 address removed from interface %d", net_if_get_by_iface(iface));
		return;
	}

	if (mgmt_event != NET_EVENT_IPV4_ADDR_ADD) {
		return;
	}

	if (cfg->ip.ipv4 == NULL) {
		return;
	}

	for (i = 0; i < NET_IF_MAX_IPV4_ADDR; i++) {
		if (cfg->ip.ipv4->unicast[i].ipv4.addr_type != NET_ADDR_DHCP) {
			continue;
		}

		if (net_addr_ntop(NET_AF_INET,
				  &cfg->ip.ipv4->unicast[i].ipv4.address.in_addr,
				  ip_buf, sizeof(ip_buf)) == NULL) {
			snprintf(ip_buf, sizeof(ip_buf), "0.0.0.0");
		}

		if (net_addr_ntop(NET_AF_INET, &cfg->ip.ipv4->gw,
				  gw_buf, sizeof(gw_buf)) == NULL) {
			snprintf(gw_buf, sizeof(gw_buf), "0.0.0.0");
		}

		k_mutex_lock(&ctx->lock, K_FOREVER);
		snprintf(ctx->ui_state.ipv4_addr, sizeof(ctx->ui_state.ipv4_addr), "%s", ip_buf);
		snprintf(ctx->ui_state.gateway_addr, sizeof(ctx->ui_state.gateway_addr),
			 "%s", gw_buf);
		ctx->ui_state.dhcp_bound = true;
		ctx->state_dirty = true;
		k_mutex_unlock(&ctx->lock);

		LOG_INF("DHCPv4 lease bound: IP %s, GW %s, lease %u s",
			ip_buf, gw_buf, cfg->dhcpv4.lease_time);

		k_sem_give(&ctx->sync_trigger_sem);
		break;
	}
}

static void ntp_sync_thread_entry(void *p1, void *p2, void *p3)
{
	struct app_clock_ctx *ctx = (struct app_clock_ctx *)p1;
	struct ntp_parsed_data ntp_data;
	char server_buf[CLOCK_UI_SERVER_NAME_MAX_LEN];
	bool dhcp_ready;
	uint32_t wait_sec;
	int ret;

	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	while (true) {
		k_mutex_lock(&ctx->lock, K_FOREVER);
		dhcp_ready = ctx->ui_state.dhcp_bound;
		if (ctx->has_dhcp_ntp) {
			snprintf(server_buf, sizeof(server_buf), "%s", ctx->dhcp_ntp_ip);
		} else {
			snprintf(server_buf, sizeof(server_buf), "%s",
				 CONFIG_APP_SNTP_SERVER_ADDRESS);
		}
		k_mutex_unlock(&ctx->lock);

		if (!dhcp_ready) {
			(void)k_sem_take(&ctx->sync_trigger_sem, K_FOREVER);
			continue;
		}

		ret = ntp_query_full(server_buf,
				     (uint16_t)CONFIG_APP_SNTP_SERVER_PORT,
				     CONFIG_APP_SNTP_TIMEOUT_MS,
				     &ntp_data);
		if (ret == 0) {
			k_mutex_lock(&ctx->lock, K_FOREVER);
			ctx->sync_uptime_ms = ntp_data.rx_uptime_ms;
			ctx->sync_unix_ms = ntp_data.unix_time_ms;
			ctx->ui_state.ntp_synced = true;
			ctx->ui_state.unix_seconds = ntp_data.unix_time_ms / MSEC_PER_SEC;
			ctx->ui_state.subsec_ms = (uint16_t)(ntp_data.unix_time_ms % MSEC_PER_SEC);
			ctx->ui_state.stratum = ntp_data.stratum;
			ctx->ui_state.precision = ntp_data.precision;
			ctx->ui_state.root_delay_us = ntp_data.root_delay_us;
			ctx->ui_state.root_dispersion_us = ntp_data.root_dispersion_us;
			snprintf(ctx->ui_state.ntp_server, sizeof(ctx->ui_state.ntp_server),
				 "%s", server_buf);
			snprintf(ctx->ui_state.ntp_resolved_ip,
				 sizeof(ctx->ui_state.ntp_resolved_ip),
				 "%s", ntp_data.resolved_ip);
			ctx->state_dirty = true;
			k_mutex_unlock(&ctx->lock);

			LOG_INF("NTP synced via %s (%s): epoch %llu.%03u, stratum %u, rtt %u ms",
				server_buf, ntp_data.resolved_ip,
				(unsigned long long)(ntp_data.unix_time_ms / MSEC_PER_SEC),
				(unsigned int)(ntp_data.unix_time_ms % MSEC_PER_SEC),
				(unsigned int)ntp_data.stratum,
				(unsigned int)ntp_data.rtt_ms);
			wait_sec = (uint32_t)CONFIG_APP_SNTP_SYNC_INTERVAL_SEC;
		} else {
			LOG_WRN("NTP query to %s failed (err %d); retrying in %u s",
				server_buf, ret, (unsigned int)APP_NTP_RETRY_INTERVAL_SEC);
			wait_sec = APP_NTP_RETRY_INTERVAL_SEC;
		}

		(void)k_sem_take(&ctx->sync_trigger_sem, K_SECONDS(wait_sec));
	}
}

static bool sample_current_state(struct app_clock_ctx *ctx,
				 uint64_t *last_displayed_frame,
				 struct clock_ui_state *out_snapshot,
				 uint32_t *ms_until_next_tick)
{
	bool should_redraw = false;

	*ms_until_next_tick = APP_UI_MAX_SLEEP_MS;

	k_mutex_lock(&ctx->lock, K_FOREVER);

	if (ctx->ui_state.ntp_synced) {
		int64_t elapsed_ms = k_uptime_get() - ctx->sync_uptime_ms;
		uint64_t now_unix_ms = ctx->sync_unix_ms;
		uint64_t current_frame;
		uint32_t remainder_ms;

		if (elapsed_ms > 0) {
			now_unix_ms += (uint64_t)elapsed_ms;
		}

		current_frame = now_unix_ms / APP_UI_SUBSEC_FRAME_MS;
		remainder_ms = (uint32_t)(now_unix_ms % APP_UI_SUBSEC_FRAME_MS);
		*ms_until_next_tick = (uint32_t)APP_UI_SUBSEC_FRAME_MS - remainder_ms;
		ctx->ui_state.unix_seconds = now_unix_ms / MSEC_PER_SEC;
		ctx->ui_state.subsec_ms = (uint16_t)(now_unix_ms % MSEC_PER_SEC);

		if (current_frame != *last_displayed_frame) {
			*last_displayed_frame = current_frame;
			should_redraw = true;
		}
	}

	if (ctx->state_dirty) {
		ctx->state_dirty = false;
		should_redraw = true;
	}

	if (should_redraw) {
		memcpy(out_snapshot, &ctx->ui_state, sizeof(*out_snapshot));
	}

	k_mutex_unlock(&ctx->lock);

	return should_redraw;
}

static void on_ui_tz_changed(int8_t offset_hours, void *user_data)
{
	struct app_clock_ctx *ctx = (struct app_clock_ctx *)user_data;

	if (ctx == NULL) {
		return;
	}

	clock_settings_save_tz_async(&ctx->settings_ctx, offset_hours);
}

static void on_ui_dtg_changed(enum clock_ui_dtg_format dtg_format, void *user_data)
{
	struct app_clock_ctx *ctx = (struct app_clock_ctx *)user_data;

	if (ctx == NULL) {
		return;
	}

	clock_settings_save_dtg_async(&ctx->settings_ctx, dtg_format);
}

int main(void)
{
	static struct app_clock_ctx app_ctx;
	struct clock_ui_state snapshot;
	uint64_t last_displayed_frame = 0ULL;
	int8_t saved_tz_offset = CLOCK_UI_TZ_DEFAULT_HOURS;
	enum clock_ui_dtg_format saved_dtg_format = CLOCK_UI_DTG_FMT_DEFAULT;
	int ret;

	memset(&app_ctx, 0, sizeof(app_ctx));
	k_mutex_init(&app_ctx.lock);
	k_sem_init(&app_ctx.sync_trigger_sem, 0, 1);

	snprintf(app_ctx.ui_state.ntp_server, sizeof(app_ctx.ui_state.ntp_server),
		 "%s", CONFIG_APP_SNTP_SERVER_ADDRESS);
	app_ctx.state_dirty = true;

	ret = clock_settings_init(&app_ctx.settings_ctx, &saved_tz_offset,
				  &saved_dtg_format);
	if (ret < 0) {
		LOG_WRN("Continuing without settings persistence (err %d)", ret);
		saved_tz_offset = CLOCK_UI_TZ_DEFAULT_HOURS;
		saved_dtg_format = CLOCK_UI_DTG_FMT_DEFAULT;
	}

	ret = clock_ui_init(&app_ctx.ui_ctx,
			    saved_tz_offset, saved_dtg_format,
			    on_ui_tz_changed, &app_ctx,
			    on_ui_dtg_changed, &app_ctx);
	if (ret < 0) {
		LOG_ERR("Clock UI initialisation failed (err %d)", ret);
		return ret;
	}

	net_mgmt_init_event_callback(&app_ctx.net_mgmt_cb,
				     net_ipv4_event_handler,
				     APP_NET_MGMT_EVENT_MASK);
	net_mgmt_add_event_callback(&app_ctx.net_mgmt_cb);

	net_mgmt_init_event_callback(&app_ctx.net_if_cb,
				     net_if_event_handler,
				     APP_NET_IF_EVENT_MASK);
	net_mgmt_add_event_callback(&app_ctx.net_if_cb);

	net_dhcpv4_init_option_callback(&app_ctx.dhcp_opt_cb,
					dhcp_option_ntp_handler,
					APP_DHCP_OPTION_NTP_SERVER,
					app_ctx.dhcp_ntp_raw,
					sizeof(app_ctx.dhcp_ntp_raw));
	net_dhcpv4_add_option_callback(&app_ctx.dhcp_opt_cb);

	net_if_foreach(start_dhcpv4_on_iface, &app_ctx);

	(void)k_thread_create(&app_ctx.ntp_thread,
			      app_ntp_thread_stack,
			      K_THREAD_STACK_SIZEOF(app_ntp_thread_stack),
			      ntp_sync_thread_entry,
			      &app_ctx, NULL, NULL,
			      APP_NTP_THREAD_PRIORITY,
			      0, K_NO_WAIT);
	(void)k_thread_name_set(&app_ctx.ntp_thread, "ntp_sync");

	while (true) {
		uint32_t sleep_ms;
		uint32_t next_tick_ms;

		if (sample_current_state(&app_ctx, &last_displayed_frame,
					 &snapshot, &next_tick_ms)) {
			clock_ui_update(&app_ctx.ui_ctx, &snapshot);
		}

		sleep_ms = clock_ui_process();
		if (sleep_ms > APP_UI_MAX_SLEEP_MS) {
			sleep_ms = APP_UI_MAX_SLEEP_MS;
		}

		if (sleep_ms > next_tick_ms) {
			sleep_ms = next_tick_ms;
		}

		if (sleep_ms < APP_UI_MIN_SLEEP_MS) {
			sleep_ms = APP_UI_MIN_SLEEP_MS;
		}

		k_msleep(sleep_ms);
	}

	return 0;
}
