# Copyright 2026 Jan-Willem Smaal <usenet@gispen.org>
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(sntp_mcxe31b)

target_sources(app PRIVATE
	src/main.c
	src/ntp.c
	src/clock_settings.c
	src/clock_ui.c
	src/clock_ui_common.c
	src/clock_ui_verbose.c
	src/clock_ui_large.c
	src/clock_ui_dtg.c
)
