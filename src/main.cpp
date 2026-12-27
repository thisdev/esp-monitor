// esp-monitor: open firmware for small desk displays (supported devices: docs/devices.md)
//
// Outgoing connections: NTP, the weather provider (DWD via Bright Sky) and, only if configured,
// Home Assistant in the local network, the quote sources and widgets with a data source of their
// own. No vendor cloud, no telemetry.
//
// Important: keep the HTTP updater at /update working in every build. The SmallTV-Ultra has no
// USB-serial chip, so a firmware without it can only be recovered by opening the case.

#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>
#include <LittleFS.h>
#include <time.h>

#include "boards/board.h"
#include "core/build_secrets.h"
#include "core/config.h"
#include "i18n/i18n.h"
#include "platform/platform.h"
#include "sources/ha.h"
#include "sources/markets.h"
#include "sources/photos.h"
#include "sources/weather.h"
#include "ui/display.h"
#include "web/web.h"

static const char *FALLBACK_AP = "esp-monitor-setup";

// Safe mode: after 3 crashes within 30 s only Wi-Fi, the web interface and the updater start, so an
// update over Wi-Fi is always possible.
bool safeMode = false;
bool apMode = false;

// ---------------------------------------------------------------- scheduling
static uint32_t rebootAt = 0;
void scheduleReboot(uint32_t delayMs) { rebootAt = millis() + delayMs; }

static uint32_t nextWeather = 0;
static bool weatherDue = true;
void requestWeather() { weatherDue = true; }
static uint32_t nextHa = 0;
static bool haDue = true;
void requestHa() { haDue = true; }

// ---------------------------------------------------------------- Wi-Fi
static bool tryConnect(const char *ssid, const char *pass, uint32_t timeoutMs) {
  if (!ssid || !ssid[0]) return false;
  WiFi.begin(ssid, pass);
  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < timeoutMs) delay(200);
  return WiFi.status() == WL_CONNECTED;
}

static void connectWifi() {
  WiFi.persistent(false);
#ifdef ESP32
  WiFi.hostname(board::HOSTNAME);  // here the name must be set before the interface starts
#endif
  WiFi.mode(WIFI_STA);
  WiFi.hostname(board::HOSTNAME);
  WiFi.setAutoReconnect(true);

  const char *ssid = cfg.wifiSsid[0] ? cfg.wifiSsid : WIFI_SSID;
  const char *pass = cfg.wifiSsid[0] ? cfg.wifiPass : WIFI_PASS;
  if (!safeMode && ssid[0]) displayMessage("esp-monitor", T(S_CONNECTING_WIFI), ssid);
  bool ok = tryConnect(ssid, pass, 20000);
  if (!ok && cfg.wifiSsid[0]) ok = tryConnect(WIFI_SSID, WIFI_PASS, 15000);  // build-time fallback
  if (!ok && !ssid[0]) {  // nothing configured: the network the stock firmware used, if the SDK kept it
    WiFi.begin();
    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) delay(200);
    ok = WiFi.status() == WL_CONNECTED;
  }
  if (ok) return;

  apMode = true;
  WiFi.mode(WIFI_AP);
  WiFi.softAP(FALLBACK_AP);
  char ap[64];
  snprintf(ap, sizeof(ap), T(S_AP_NAME), FALLBACK_AP);
  displayMessage(T(S_NO_WIFI), ap, "http://192.168.4.1");
}

// ---------------------------------------------------------------- setup / loop
void setup() {
  Serial.begin(115200);
  safeMode = platform::crashedRepeatedly();
  configLoad();
  i18nSet(cfg.lang);
  mkBegin();
  displayInit();

  LittleFSConfig fsCfg;
  fsCfg.setAutoFormat(false);  // never erase existing data without asking
  LittleFS.setConfig(fsCfg);
  fsOk = LittleFS.begin();

  connectWifi();
  if (!apMode) {
    configTime(cfg.tzPosix, cfg.ntp);
    MDNS.begin(board::HOSTNAME);
    MDNS.addService("http", "tcp", 80);
  }
  webBegin(safeMode);

  if (safeMode) {
    displayMessage(T(S_SAFE_MODE), T(S_CRASHED), (WiFi.localIP().toString() + "/update").c_str());
  } else if (!apMode) {
    displayShow(SCR_HOME);
  }
}

void loop() {
  webLoop();
#ifdef ESP8266
  if (!apMode) MDNS.update();  // on the ESP32 a task does this
#endif

  static bool stable = false;
  if (!stable && millis() > 30000) {
    stable = true;
    platform::ranStable();
  }
  if (rebootAt && (int32_t)(millis() - rebootAt) >= 0) ESP.restart();

  if (apMode) {
    // after 10 minutes without a connected client, try Wi-Fi again
    if (millis() > 600000 && WiFi.softAPgetStationNum() == 0) ESP.restart();
    return;
  }
  if (safeMode) return;

  bool synced = time(nullptr) > 1700000000;
  if (WiFi.status() == WL_CONNECTED && synced && (weatherDue || (int32_t)(millis() - nextWeather) >= 0)) {
    weatherDue = false;
    bool ok = weatherFetch();
    nextWeather = millis() + (ok ? cfg.weatherMin * 60000UL : 120000UL);
    ScreenId s = displayCurrent();
    if (s == SCR_HOME || s == SCR_FORECAST || s == SCR_HOURLY) displayRefresh();
  }

  if (WiFi.status() == WL_CONNECTED && haConfigured() && (haDue || (int32_t)(millis() - nextHa) >= 0)) {
    haDue = false;
    haPoll();  // screens redraw by themselves when a value changes
    nextHa = millis() + cfg.haPollSec * 1000UL;
  }

  if (synced) mkLoop();

  if (WiFi.status() == WL_CONNECTED) {
    for (ScreenId i = SCR_BUILTIN_COUNT; i < screenCount(); i++)
      if (screenAt(i).loop && displayUses(i)) screenAt(i).loop();
  }

  displayLoop();
}
