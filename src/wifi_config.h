#pragma once

// ─── Edit these with your WiFi credentials ──────────────────────────────────
//
// If WIFI_SSID is left empty (""), the pet skips NTP sync at boot and the
// time-of-day backgrounds fall back to the "Day" phase. So you can leave it
// blank for offline use.

#define WIFI_SSID      ""
#define WIFI_PASSWORD  ""

// POSIX TZ string for the clock, bedtime and day/night. Default is US
// Eastern (EST/EDT with US DST rules). The RTC keeps local wall time, so
// after a change, connect to Wi-Fi once to set the clock again.
// Reference: https://github.com/nayarsystems/posix_tz_db/blob/master/zones.csv
#ifndef NTP_TZ_STRING
#define NTP_TZ_STRING  "EST5EDT,M3.2.0,M11.1.0"
#endif

#define NTP_SERVER_1   "de.pool.ntp.org"
#define NTP_SERVER_2   "pool.ntp.org"
