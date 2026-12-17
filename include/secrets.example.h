// Optional build-time defaults. Copy this file to include/secrets.h and fill it in.
// include/secrets.h is listed in .gitignore and must never be committed.
//
// Without this file the device opens the access point "esp-monitor-setup" on first start;
// Wi-Fi and the admin password can then be set in the web interface instead.
#pragma once

#define WIFI_SSID "your-wifi"
#define WIFI_PASS "your-wifi-password"

// Protects the web interface's settings and /update (empty = no password, not recommended).
// At least 8 characters.
#define OTA_USER "admin"
#define OTA_PASS "change-me-please"
