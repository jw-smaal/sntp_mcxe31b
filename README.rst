MCXE31B SNTP Clock Application
##############################

Overview
********

This Zephyr RTOS application runs on the NXP FRDM-MCXE31B board with the
NXP LCD-PAR-S035 parallel 8080 display and GT911 touch shield (ST7796S,
480x320 RGB565). It acquires an IPv4 lease over Ethernet via DHCPv4, looks
for an NTP server in DHCPv4 Option 42 (falling back to
``CONFIG_APP_SNTP_SERVER_ADDRESS``), queries NTPv4 time over UDP port 123,
and draws the clock with LVGL.

Display Views
*************

The application starts in the verbose view. Tapping the screen cycles through
three views: Verbose -> Large Clock -> Military DTG -> Verbose.

* **Verbose view:** Shows local time, calendar date, Ethernet/DHCP/NTP status,
  IPv4 address, gateway, active NTP server, stratum, root delay, and root
  dispersion. Includes a timezone dropdown (``UTC-12 YANKEE`` through
  ``UTC+12 MIKE``, omitting Juliet per ACP 121, plus ``UTC+13`` and
  ``UTC+14``) and a button to switch the DTG view between 6-digit and 8-digit
  format.
* **Large Clock view:** Black background (``#000000``) showing scaled local
  time, date with the selected timezone, and a 25 Hz sub-second indicator
  moving left to right along the bottom edge (hidden at ``t = 0.0 s``).
* **Military DTG (Zulu) view:** Black background (``#000000``) showing the
  ACP 121 Zulu Date-Time Group in either 6-digit (``DDHHMMZ``) or 8-digit
  (``DDHHMMSSZ``, with seconds in grey) format, uppercase month and two-digit
  year (``MMM YY``), a local zone time line (``LOCAL (<ZONE>) HH:MM:SS``),
  Day of Year (``DOY``), UTC ISO date, stratum, and the bottom-edge
  sub-second indicator.

.. list-table::
   :widths: 50 50

   * - .. image:: docs/images/verbose_view.jpg
          :alt: Verbose view on FRDM-MCXE31B with LCD-PAR-S035

       Verbose view on FRDM-MCXE31B with LCD-PAR-S035.
     - .. image:: docs/images/large_clock_view.jpg
          :alt: Large Clock view showing local time and NATO timezone

       Large Clock view.
   * - .. image:: docs/images/dtg_view.jpg
          :alt: Military DTG (Zulu) view in 6-digit format on FRDM-MCXE31B

       Military DTG (Zulu) view (6-digit format).
     - .. image:: docs/images/dtg_view_dark.jpg
          :alt: Military DTG (Zulu) view in low light

       Military DTG (Zulu) view in low light.

Networking and Timekeeping
**************************

* Ethernet IPv4 DHCPv4 with link up/down and address add/remove monitoring.
* Automatic NTP server discovery via DHCPv4 Option 42 with Kconfig fallback.
* SNTP client in a dedicated background thread so DNS and UDP timeouts do not
  block the LVGL loop.
* Sub-second alignment using the 32-bit NTP fractional timestamp with RTT/2
  delay compensation, stepped on each poll and advanced via
  ``k_uptime_get()`` between polls.

Non-Volatile Storage
********************

Selected preferences are stored in internal C40 flash using Zephyr Settings
and ZMS:

* ``clock/utc_offset``: Signed whole-hour UTC offset (``-12`` to ``+14``).
* ``clock/dtg_format``: Military DTG format (``6`` or ``8``).

The active display view is not saved; the clock always boots into the verbose
view.

``boards/frdm_mcxe31b.overlay`` shrinks ``code_partition`` by 32 KiB to create
``storage_partition`` at flash offset ``0x003cc000`` (CPU address
``0x007cc000``, four 8 KiB erase blocks) and assigns
``zephyr,settings-partition`` to it.

Source Layout
*************

* ``src/main.c``: Network event handlers, SNTP sync thread, and LVGL main loop.
* ``src/ntp.c``, ``src/ntp.h``: NTPv4 UDP query and packet parser.
* ``src/clock_settings.c``, ``src/clock_settings.h``: Asynchronous ZMS
  settings persistence.
* ``src/clock_ui.c``, ``src/clock_ui.h``: View controller and screen cycling.
* ``src/clock_ui_common.c``, ``src/clock_ui_common.h``: Shared palette,
  timezone/NATO formatting, and bottom-edge sub-second indicator.
* ``src/clock_ui_verbose.c``, ``src/clock_ui_verbose.h``: Verbose status and
  settings screen.
* ``src/clock_ui_large.c``, ``src/clock_ui_large.h``: Large clock screen.
* ``src/clock_ui_dtg.c``, ``src/clock_ui_dtg.h``: Military DTG (Zulu) screen.
* ``boards/frdm_mcxe31b.overlay``: Flash partition layout for ZMS settings.

Building
********

Activate the Zephyr Python virtual environment and run:

.. code-block:: bash

   ./compile_mcxe31b.sh

Or run ``west`` directly:

.. code-block:: bash

   west build -p always -b frdm_mcxe31b --shield lcd_par_s035_8080

Note: ``prj.conf`` sets ``CONFIG_ARM_MPU_SRAM_WRITE_THROUGH=y`` so FlexIO
eDMA reads coherent LVGL framebuffers while the Cortex-M7 data cache is
enabled.

Configuration
*************

Application options in ``Kconfig``:

* ``CONFIG_APP_SNTP_SERVER_ADDRESS``: Fallback NTP hostname or IPv4 address
  (default: ``pool.ntp.org``).
* ``CONFIG_APP_SNTP_SERVER_PORT``: NTP UDP port (default: ``123``).
* ``CONFIG_APP_SNTP_TIMEOUT_MS``: NTP reply timeout in milliseconds
  (default: ``4000``).
* ``CONFIG_APP_SNTP_SYNC_INTERVAL_SEC``: Resynchronisation interval in
  seconds (default: ``60``).
