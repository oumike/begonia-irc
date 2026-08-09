#pragma once

// Compile-time defaults for begonia-irc.
//
// WIFI_SSID / WIFI_PASS are injected from platformio.ini build_flags. The
// fallbacks below only apply if those flags are absent.

#ifndef WIFI_SSID
#define WIFI_SSID "rhinohome"
#endif

#ifndef WIFI_PASS
#define WIFI_PASS "fishfood is smelly"
#endif

#define DEFAULT_NICK     "BegoniaUser"
#define DEFAULT_USER     "begonia"
#define DEFAULT_REALNAME "begonia-irc"
#define IRC_DEFAULT_PORT 6667

// --- Time / NTP ---
// TODO: make the timezone user-configurable. Hardcoded to US Eastern for now.
// POSIX TZ string (handles EST/EDT daylight-saving transitions automatically).
#define TIME_TZ      "EST5EDT,M3.2.0,M11.1.0"
#define NTP_SERVER1  "pool.ntp.org"
#define NTP_SERVER2  "time.nist.gov"
