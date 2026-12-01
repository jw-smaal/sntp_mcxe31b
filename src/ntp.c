/*
 * Copyright 2026 Jan-Willem Smaal <usenet@gispen.org>
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file ntp.c
 * @author Jan-Willem Smaal <usenet@gispen.org>
 * @date 2026-12-01
 * @brief NTPv4 client query and packet parsing implementation.
 */

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/net/net_ip.h>
#include <zephyr/net/socket.h>
#include <zephyr/sys/byteorder.h>

#include "ntp.h"

LOG_MODULE_REGISTER(ntp_client, CONFIG_LOG_DEFAULT_LEVEL);

/**
 * @brief Convert an NTP Q16.16 fixed-point short duration to microseconds.
 *
 * @param q16_16_val Host-order 32-bit Q16.16 value.
 * @return Duration in microseconds.
 */
static uint32_t ntp_q16_16_to_usec(uint32_t q16_16_val)
{
	uint64_t integer_sec = (uint64_t)(q16_16_val >> NTP_Q16_16_SHIFT);
	uint64_t frac_part = (uint64_t)(q16_16_val & NTP_Q16_16_FRAC_MASK);
	uint64_t total_us;

	total_us = (integer_sec * NTP_USEC_PER_SEC) +
		   ((frac_part * NTP_USEC_PER_SEC) >> NTP_Q16_16_SHIFT);

	if (total_us > (uint64_t)UINT32_MAX) {
		return UINT32_MAX;
	}

	return (uint32_t)total_us;
}

const char *ntp_sync_status(uint8_t stratum)
{
	if (stratum == NTP_STRATUM_KOD) {
		return "SYNC: ERROR";
	} else if (stratum == NTP_STRATUM_PRIMARY) {
		return "SYNC: Primary";
	} else if (stratum <= NTP_STRATUM_SECONDARY_GOOD_MAX) {
		return "SYNC: OK";
	} else if (stratum <= NTP_STRATUM_MAX_VALID) {
		return "SYNC: Unstable";
	} else {
		return "SYNC: UNSYNC";
	}
}

uint64_t ntp_to_unix(uint64_t ntp_ts)
{
	uint64_t tx_host = sys_be64_to_cpu(ntp_ts);
	uint32_t ntp_seconds = (uint32_t)(tx_host >> NTP_TIMESTAMP_SEC_SHIFT);

	if (ntp_seconds == 0U) {
		return 0ULL;
	}

	if ((ntp_seconds & NTP_SECONDS_MSB_MASK) != 0U) {
		if ((uint64_t)ntp_seconds >= NTP_UNIX_OFFSET_SEC) {
			return (uint64_t)ntp_seconds - NTP_UNIX_OFFSET_SEC;
		} else {
			return 0ULL;
		}
	} else {
		return (uint64_t)ntp_seconds +
		       (NTP_ERA_ROLLOVER_SEC - NTP_UNIX_OFFSET_SEC);
	}
}

uint64_t ntp_to_unix_ms(uint64_t ntp_ts)
{
	uint64_t unix_sec = ntp_to_unix(ntp_ts);
	uint64_t ts_host;
	uint64_t frac_bits;
	uint64_t frac_ms;

	if (unix_sec == 0ULL) {
		return 0ULL;
	}

	ts_host = sys_be64_to_cpu(ntp_ts);
	frac_bits = ts_host & NTP_TIMESTAMP_FRAC_MASK;
	frac_ms = ((frac_bits * NTP_MSEC_PER_SEC) + NTP_TIMESTAMP_FRAC_ROUND) >>
		  NTP_TIMESTAMP_SEC_SHIFT;

	return (unix_sec * NTP_MSEC_PER_SEC) + frac_ms;
}

static int ntp_resolve_ipv4(const char *server_host,
			    uint16_t port,
			    struct net_sockaddr_in *out_addr,
			    char *ip_str,
			    size_t ip_str_len)
{
	struct zsock_addrinfo hints;
	struct zsock_addrinfo *res = NULL;
	char port_str[NTP_PORT_STR_MAX_LEN];
	int ret;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = NET_AF_INET;
	hints.ai_socktype = NET_SOCK_DGRAM;
	hints.ai_protocol = NET_IPPROTO_UDP;

	snprintf(port_str, sizeof(port_str), "%u", (unsigned int)port);

	ret = zsock_getaddrinfo(server_host, port_str, &hints, &res);
	if ((ret != 0) || (res == NULL)) {
		LOG_ERR("DNS resolution failed for %s (err %d)", server_host, ret);
		return -EHOSTUNREACH;
	}

	memcpy(out_addr, res->ai_addr, sizeof(*out_addr));
	zsock_freeaddrinfo(res);

	if (zsock_inet_ntop(NET_AF_INET, &out_addr->sin_addr, ip_str, ip_str_len) == NULL) {
		snprintf(ip_str, ip_str_len, "0.0.0.0");
	}

	return 0;
}

int ntp_query_full(const char *server_host,
		   uint16_t port,
		   int32_t timeout_ms,
		   struct ntp_parsed_data *out_data)
{
	struct net_sockaddr_in server_addr;
	struct ntp_packet tx_pkt;
	struct ntp_packet rx_pkt;
	struct zsock_pollfd pfd;
	char ip_buf[NTP_IPV4_STR_MAX_LEN];
	int64_t t1_ms;
	int64_t t4_ms;
	int64_t rtt_ms;
	int64_t server_proc_ms;
	int64_t one_way_ms;
	uint64_t t2_unix_ms;
	uint64_t t3_unix_ms;
	int sock;
	int ret;
	ssize_t rx_len;

	if ((server_host == NULL) || (out_data == NULL) || (timeout_ms <= 0)) {
		return -EINVAL;
	}

	memset(out_data, 0, sizeof(*out_data));
	memset(&server_addr, 0, sizeof(server_addr));
	memset(&tx_pkt, 0, sizeof(tx_pkt));
	memset(&rx_pkt, 0, sizeof(rx_pkt));

	ret = ntp_resolve_ipv4(server_host, port, &server_addr, ip_buf, sizeof(ip_buf));
	if (ret < 0) {
		return ret;
	}

	sock = zsock_socket(NET_AF_INET, NET_SOCK_DGRAM, NET_IPPROTO_UDP);
	if (sock < 0) {
		ret = -errno;
		LOG_ERR("Failed to open UDP socket (err %d)", ret);
		return ret;
	}

	tx_pkt.li_vn_mode = (uint8_t)((0U << NTP_LI_SHIFT) |
				      (NTP_VERSION_4 << NTP_VN_SHIFT) |
				      NTP_MODE_CLIENT);

	t1_ms = k_uptime_get();
	ret = (int)zsock_sendto(sock, &tx_pkt, sizeof(tx_pkt), 0,
				(struct net_sockaddr *)&server_addr,
				sizeof(server_addr));
	if (ret < 0) {
		ret = -errno;
		LOG_ERR("Failed to send NTP request to %s (err %d)", ip_buf, ret);
		(void)zsock_close(sock);
		return ret;
	}

	pfd.fd = sock;
	pfd.events = ZSOCK_POLLIN;
	pfd.revents = 0;

	ret = zsock_poll(&pfd, 1, timeout_ms);
	if (ret < 0) {
		ret = -errno;
		LOG_ERR("Poll error waiting for NTP reply (err %d)", ret);
		(void)zsock_close(sock);
		return ret;
	}

	if (ret == 0) {
		LOG_WRN("Timed out waiting for NTP reply from %s", ip_buf);
		(void)zsock_close(sock);
		return -ETIMEDOUT;
	}

	rx_len = zsock_recv(sock, &rx_pkt, sizeof(rx_pkt), 0);
	t4_ms = k_uptime_get();
	(void)zsock_close(sock);

	if (rx_len < 0) {
		ret = -errno;
		LOG_ERR("Failed to receive NTP reply (err %d)", ret);
		return ret;
	}

	if ((size_t)rx_len < sizeof(rx_pkt)) {
		LOG_ERR("Short NTP packet received (%zd bytes)", rx_len);
		return -EMSGSIZE;
	}

	t2_unix_ms = ntp_to_unix_ms(rx_pkt.recv_timestamp);
	t3_unix_ms = ntp_to_unix_ms(rx_pkt.transmit_timestamp);

	rtt_ms = t4_ms - t1_ms;
	if (rtt_ms < 0) {
		rtt_ms = 0;
	}

	server_proc_ms = 0;
	if ((t2_unix_ms != 0ULL) && (t3_unix_ms >= t2_unix_ms)) {
		server_proc_ms = (int64_t)(t3_unix_ms - t2_unix_ms);
	}

	one_way_ms = 0;
	if (rtt_ms > server_proc_ms) {
		one_way_ms = (rtt_ms - server_proc_ms) / NTP_RTT_HALF_DIV;
	}

	out_data->leap_indicator = (rx_pkt.li_vn_mode >> NTP_LI_SHIFT) & NTP_LI_MASK;
	out_data->version = (rx_pkt.li_vn_mode >> NTP_VN_SHIFT) & NTP_VN_MASK;
	out_data->mode = rx_pkt.li_vn_mode & NTP_MODE_MASK;
	out_data->stratum = rx_pkt.stratum;
	out_data->poll = rx_pkt.poll;
	out_data->precision = rx_pkt.precision;
	out_data->root_delay_us = ntp_q16_16_to_usec(net_ntohl(rx_pkt.root_delay));
	out_data->root_dispersion_us = ntp_q16_16_to_usec(net_ntohl(rx_pkt.root_dispersion));
	out_data->ref_id = net_ntohl(rx_pkt.ref_id);
	out_data->rx_uptime_ms = t4_ms;
	out_data->rtt_ms = (uint32_t)rtt_ms;
	if (t3_unix_ms != 0ULL) {
		out_data->unix_time_ms = t3_unix_ms + (uint64_t)one_way_ms;
		out_data->unix_seconds = out_data->unix_time_ms / NTP_MSEC_PER_SEC;
	} else {
		out_data->unix_time_ms = 0ULL;
		out_data->unix_seconds = 0ULL;
	}
	snprintf(out_data->resolved_ip, sizeof(out_data->resolved_ip), "%s", ip_buf);

	if (out_data->mode != NTP_MODE_SERVER) {
		LOG_ERR("Unexpected NTP mode %u", out_data->mode);
		return -EINVAL;
	}

	if (out_data->stratum == NTP_STRATUM_KOD) {
		LOG_WRN("Received Kiss-o'-Death packet from %s", ip_buf);
		return -EBUSY;
	}

	if (out_data->unix_seconds == 0ULL) {
		LOG_ERR("Invalid zero transmit timestamp from %s", ip_buf);
		return -EINVAL;
	}

	return 0;
}
