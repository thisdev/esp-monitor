// Build-time defaults for Wi-Fi and the admin password.
//
// include/secrets.h is optional and never committed (see include/secrets.example.h). Without it
// the device starts its own access point "esp-monitor-setup", where Wi-Fi and the admin password
// can be set in the web interface. Values set there take precedence over these defaults.
#pragma once

// Release builds (scripts/build-release.sh) set NO_SECRETS, so they never contain local values.
#if __has_include("secrets.h") && !defined(NO_SECRETS)
#include "secrets.h"
#endif

#ifndef WIFI_SSID
#define WIFI_SSID ""
#endif
#ifndef WIFI_PASS
#define WIFI_PASS ""
#endif
#ifndef OTA_USER
#define OTA_USER "admin"
#endif
#ifndef OTA_PASS
#define OTA_PASS ""
#endif
