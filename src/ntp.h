/*
 * Copyright 2026 Jan-Willem Smaal <usenet@gispen.org>
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file ntp.h
 * @author Jan-Willem Smaal <usenet@gispen.org>
 * @date 2026-12-01
 * @brief NTPv4 client packet definitions and query interface.
 */

#ifndef NTP_H_
#define NTP_H_

#include <stdint.h>
#include <zephyr/net/socket.h>
#include <zephyr/sys/util.h>

/** @brief Offset in seconds between NTP epoch (1900-01-01) and Unix epoch (1970-01-01). */
#define NTP_UNIX_OFFSET_SEC		2208988800ULL

/** @brief NTP 32-bit epoch rollover wrap value (2^32 seconds). */
#define NTP_ERA_ROLLOVER_SEC		0x100000000ULL

/** @brief Bitmask for the most significant bit of a 32-bit NTP seconds value. */
#define NTP_SECONDS_MSB_MASK		0x80000000U

/** @brief Standard NTP UDP port number. */
#define NTP_DEFAULT_PORT		123U

/** @brief Bit shift for the Leap Indicator field in li_vn_mode. */
#define NTP_LI_SHIFT			6U

/** @brief Bitmask for the Leap Indicator field after shifting. */
#define NTP_LI_MASK			0x03U

/** @brief Bit shift for the Version Number field in li_vn_mode. */
#define NTP_VN_SHIFT			3U

/** @brief Bitmask for the Version Number field after shifting. */
#define NTP_VN_MASK			0x07U

/** @brief Bitmask for the Mode field in li_vn_mode. */
#define NTP_MODE_MASK			0x07U

/** @brief NTP protocol version 4. */
#define NTP_VERSION_4			4U

/** @brief NTP client mode value. */
#define NTP_MODE_CLIENT			3U

/** @brief NTP server mode value. */
#define NTP_MODE_SERVER			4U

/** @brief Stratum value indicating Kiss-o'-Death or unspecified. */
#define NTP_STRATUM_KOD			0U

/** @brief Stratum value indicating a primary reference clock. */
#define NTP_STRATUM_PRIMARY		1U

/** @brief Maximum stratum value considered healthy secondary sync. */
#define NTP_STRATUM_SECONDARY_GOOD_MAX	4U

/** @brief Maximum valid stratum value per RFC 5905. */
#define NTP_STRATUM_MAX_VALID		15U

/** @brief Stratum value indicating an unsynchronised clock. */
#define NTP_STRATUM_UNSYNCHRONISED	16U

/** @brief Fractional mask for NTP Q16.16 fixed-point short format. */
#define NTP_Q16_16_FRAC_MASK		0xFFFFULL

/** @brief Integer shift for NTP Q16.16 fixed-point short format. */
#define NTP_Q16_16_SHIFT		16U

/** @brief Bit shift to extract the upper 32-bit seconds field from a 64-bit NTP timestamp. */
#define NTP_TIMESTAMP_SEC_SHIFT		32U

/** @brief Bitmask for the lower 32-bit fractional field of a 64-bit NTP timestamp. */
#define NTP_TIMESTAMP_FRAC_MASK		0xFFFFFFFFULL

/** @brief Half-LSB rounding constant (2^31) for 32-bit NTP fractional conversion. */
#define NTP_TIMESTAMP_FRAC_ROUND	0x80000000ULL

/** @brief Milliseconds per second conversion factor. */
#define NTP_MSEC_PER_SEC		1000ULL

/** @brief Microseconds per second conversion factor. */
#define NTP_USEC_PER_SEC		1000000ULL

/** @brief Divisor to estimate one-way flight delay from symmetric round-trip time. */
#define NTP_RTT_HALF_DIV		2

/** @brief Maximum length of an IPv4 address string including NUL terminator. */
#define NTP_IPV4_STR_MAX_LEN		NET_IPV4_ADDR_LEN

/** @brief Maximum length of a port string buffer (e.g., "65535\0"). */
#define NTP_PORT_STR_MAX_LEN		6U

/**
 * @brief Wire-format NTPv4 packet structure (48 bytes, network byte order).
 */
struct ntp_packet {
	uint8_t li_vn_mode;
	uint8_t stratum;
	int8_t poll;
	int8_t precision;
	uint32_t root_delay;
	uint32_t root_dispersion;
	uint32_t ref_id;
	uint64_t ref_timestamp;
	uint64_t orig_timestamp;
	uint64_t recv_timestamp;
	uint64_t transmit_timestamp;
} __packed;

/**
 * @brief Host-order parsed NTPv4 response data.
 */
struct ntp_parsed_data {
	uint8_t leap_indicator;
	uint8_t version;
	uint8_t mode;
	uint8_t stratum;
	int8_t poll;
	int8_t precision;
	uint32_t root_delay_us;
	uint32_t root_dispersion_us;
	uint32_t ref_id;
	uint64_t unix_seconds;
	uint64_t unix_time_ms;
	int64_t rx_uptime_ms;
	uint32_t rtt_ms;
	char resolved_ip[NTP_IPV4_STR_MAX_LEN];
};

/**
 * @brief Return a human-readable synchronisation status description for a stratum value.
 *
 * @param stratum NTP server stratum level (0..16).
 * @return Pointer to a constant status string.
 */
const char *ntp_sync_status(uint8_t stratum);

/**
 * @brief Convert a 64-bit network byte order NTP timestamp to Unix epoch seconds.
 *
 * Handles both Era 0 (MSB set, 1968..2036) and Era 1 (MSB clear, 2036..2104)
 * per RFC 5905.
 *
 * @param ntp_ts 64-bit NTP timestamp in big-endian wire format.
 * @return Unix timestamp in seconds since 1970-01-01 00:00:00 UTC, or 0 if invalid.
 */
uint64_t ntp_to_unix(uint64_t ntp_ts);

/**
 * @brief Convert a 64-bit network byte order NTP timestamp to Unix epoch milliseconds.
 *
 * Preserves the lower 32-bit NTP fractional second field rounded to the nearest
 * millisecond, handling both Era 0 and Era 1 per RFC 5905.
 *
 * @param ntp_ts 64-bit NTP timestamp in big-endian wire format.
 * @return Unix timestamp in milliseconds since 1970-01-01 00:00:00.000 UTC, or 0 if invalid.
 */
uint64_t ntp_to_unix_ms(uint64_t ntp_ts);

/**
 * @brief Query an NTPv4 server by hostname or IPv4 string and parse the full response.
 *
 * Resolves @p server_host via IPv4 DNS/address lookup, sends an NTPv4 client
 * request on @p port, waits up to @p timeout_ms for the reply, validates the
 * server mode and stratum, and populates @p out_data.
 *
 * @param server_host Hostname or IPv4 address string of the NTP server.
 * @param port UDP port number (typically NTP_DEFAULT_PORT).
 * @param timeout_ms Receive timeout in milliseconds.
 * @param out_data Pointer to caller-allocated structure to receive parsed fields.
 * @return 0 on success, or a negative errno code on failure.
 */
int ntp_query_full(const char *server_host,
		   uint16_t port,
		   int32_t timeout_ms,
		   struct ntp_parsed_data *out_data);

#endif /* NTP_H_ */
