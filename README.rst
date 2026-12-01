MCXE31B SNTP Clock Application
##############################

Overview
********

This Zephyr RTOS application targets the NXP FRDM-MCXE31B development board
with the NXP LCD-PAR-S035 parallel 8080 display shield (ST7796S, 480x320
RGB565). It acquires an IPv4 lease via Ethernet DHCPv4, discovers an NTP
server through DHCPv4 Option 42 (or falls back to ``CONFIG_APP_SNTP_SERVER_ADDRESS``),
queries NTPv4 time and quality metrics, and renders a UTC digital clock using LVGL.

Features
********

* Ethernet IPv4 configuration via DHCPv4.
* Automatic NTP server discovery via DHCPv4 Option 42 with Kconfig fallback.
* Dedicated background thread for DNS resolution and NTPv4 queries so network
  timeouts do not stall display updates.
* Local 1-second UTC clock progression using ``k_uptime_get()`` between
  periodic NTP resynchronisations.
* LVGL display showing UTC time, calendar date, synchronisation status,
  stratum, root delay, root dispersion, IPv4 address, gateway, and active NTP
  server.

Building
********

Activate the Zephyr Python virtual environment and run:

.. code-block:: bash

   ./compile_mcxe31b.sh

Or manually:

.. code-block:: bash

   west build -b frdm_mcxe31b --shield lcd_par_s035_8080

Configuration
*************

Key Kconfig options in ``Kconfig``:

* ``CONFIG_APP_SNTP_SERVER_ADDRESS``: Fallback NTP hostname or IPv4 address
  (default: ``pool.ntp.org``).
* ``CONFIG_APP_SNTP_SERVER_PORT``: NTP UDP port (default: ``123``).
* ``CONFIG_APP_SNTP_TIMEOUT_MS``: NTP reply timeout in milliseconds (default: ``4000``).
* ``CONFIG_APP_SNTP_SYNC_INTERVAL_SEC``: Resynchronisation interval in seconds
  (default: ``60``).
