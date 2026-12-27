// esp-monitor installer: a minimal firmware that fits next to the stock firmware.
//
// The stock firmware can only install images up to about 480 KB (it keeps itself until the new
// one is written). esp-monitor is larger, so the first install takes two steps:
//   1. install this installer from the stock firmware's update page,
//   2. upload the full firmware to the installer (http://<device>/ or /update).
// See docs/flashing.md. Built with "pio run -e installer".
#include <Arduino.h>
#include <ESP8266HTTPUpdateServer.h>
#include <ESP8266WebServer.h>
#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>
#include <TFT_eSPI.h>

#include "core/build_secrets.h"

static ESP8266WebServer server(80);
static ESP8266HTTPUpdateServer updater;
static TFT_eSPI lcd;
static const char *HOSTNAME = "esp-monitor";
static const char *AP_NAME = "esp-monitor-setup";

static const char PAGE[] PROGMEM = R"HTML(<!doctype html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>esp-monitor installer</title>
<style>body{font:16px system-ui,sans-serif;background:#000;color:#f5f5f7;max-width:520px;margin:40px auto;padding:0 16px}
form{background:#1c1c1e;border-radius:16px;padding:18px}input,button{font:inherit;margin-top:12px}
button{background:#0a84ff;color:#fff;border:0;border-radius:10px;padding:9px 16px}p{color:#98989f}</style></head>
<body><h1>esp-monitor installer</h1><p>Step 2 of 2: choose <b>smalltv-ultra-firmware.bin</b> from the release
(or <code>.pio/build/smalltv-ultra/firmware.bin</code>) and upload it. The device restarts with esp-monitor.</p>
<form method="POST" action="/update" enctype="multipart/form-data"><input type="file" name="firmware" accept=".bin">
<br><button>Install</button></form></body></html>)HTML";

static void show(const String &a, const String &b, const String &c) {
  lcd.fillScreen(TFT_BLACK);
  lcd.setTextColor(TFT_WHITE, TFT_BLACK);
  lcd.setTextDatum(MC_DATUM);
  lcd.drawString("esp-monitor", 120, 80, 4);
  lcd.setTextColor(0x867F, TFT_BLACK);
  lcd.drawString(a, 120, 120, 2);
  lcd.setTextColor(TFT_WHITE, TFT_BLACK);
  lcd.drawString(b, 120, 145, 2);
  lcd.drawString(c, 120, 170, 2);
}

static bool waitConnected(uint32_t ms) {
  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < ms) delay(200);
  return WiFi.status() == WL_CONNECTED;
}

void setup() {
  pinMode(PIN_BACKLIGHT, OUTPUT);
  digitalWrite(PIN_BACKLIGHT, LOW);  // backlight on (active low)
  lcd.init();
  lcd.setRotation(0);
  show("Installer", "Connecting to Wi-Fi", "");

  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.hostname(HOSTNAME);
  bool ok = false;
  if (WIFI_SSID[0]) {
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    ok = waitConnected(20000);
  }
  if (!ok) {  // the network the stock firmware used, if the SDK kept it
    WiFi.begin();
    ok = waitConnected(15000);
  }
  if (ok) {
    MDNS.begin(HOSTNAME);
    MDNS.addService("http", "tcp", 80);
    show("Installer: upload the firmware", "http://" + WiFi.localIP().toString(), "esp-monitor.local");
  } else {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_NAME);
    show("Installer: join Wi-Fi", AP_NAME, "then open http://192.168.4.1");
  }
  // same credentials as the full firmware's defaults (no password if none was set at build time)
  updater.setup(&server, "/update", OTA_USER, OTA_PASS);
  server.on("/", HTTP_GET, []() {
    if (OTA_PASS[0] && !server.authenticate(OTA_USER, OTA_PASS)) return server.requestAuthentication();
    server.send_P(200, "text/html; charset=utf-8", PAGE);
  });
  server.on("/api/status", HTTP_GET, []() { server.send(200, "application/json", "{\"m\":\"esp-monitor-installer\",\"free_sketch\":" + String(ESP.getFreeSketchSpace()) + "}"); });
  server.begin();
}

void loop() {
  server.handleClient();
  MDNS.update();
}
