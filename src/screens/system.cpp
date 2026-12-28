// System: IP address, Wi-Fi signal, uptime, memory, data sources, firmware version.
#include <ESP8266WiFi.h>

#include "core/config.h"
#include "screens/screens.h"
#include "sources/ha.h"
#include "sources/weather.h"
#include "ui/gfx.h"
#include "sources/photos.h"

using namespace ui;

void systemDraw(bool full) {
  if (!full && now.tm_sec % 5) return;
  if (full) title(T(S_SYSTEM));
  const int X = 10, Y = 40 + XH / 8, CWD = W - 2 * X, ROWS = 7, RH = (SAFE_B - Y) / ROWS;
  if (full) card(X, Y, CWD, RH * ROWS, 14, CARD);
  int i = 0;
  char b[48];
  auto row = [&](const char *k, const char *v, uint16_t c) {
    int y = Y + i * RH;
    if (!full) tft.fillRect(X + 100, y + 4, CWD - 110, RH - 8, CARD);
    if (full) {
      text(k, X + 14, y + RH / 2 + 5, LEFT, L1, CARD, F_T13);
      if (i < ROWS - 1) tft.drawFastHLine(X + 14, y + RH - 1, CWD - 14, SEP);
    }
    text(fit(v, CWD - 110, F_T13), X + CWD - 14, y + RH / 2 + 5, RIGHT, c, CARD, F_T13);
    i++;
  };
  bool sta = WiFi.status() == WL_CONNECTED;
  row(T(S_IP_ADDRESS), (sta ? WiFi.localIP() : WiFi.softAPIP()).toString().c_str(), L2);
  if (sta) {
    int r = WiFi.RSSI();
    snprintf(b, sizeof(b), "%d dBm", r);
    row(T(S_WIFI), b, r > -67 ? L2 : r > -75 ? YELLOW : ORANGE);
  } else {
    row(T(S_WIFI), T(S_ACCESS_POINT), ORANGE);
  }
  uint32_t s = millis() / 1000;
  if (s >= 86400) snprintf(b, sizeof(b), T(S_UPTIME_DAYS), (unsigned)(s / 86400), (unsigned)(s / 3600 % 24));
  else snprintf(b, sizeof(b), T(S_UPTIME_HOURS), (unsigned)(s / 3600), (unsigned)(s / 60 % 60));
  row(T(S_UPTIME), b, L2);
  snprintf(b, sizeof(b), T(S_KB_FREE), ESP.getFreeHeap() / 1024);
  row(T(S_MEMORY), b, L2);
  if (wx.updated) {
    struct tm u;
    localtime_r(&wx.updated, &u);
    row(T(S_WEATHER), hhmm(u.tm_hour * 60 + u.tm_min).c_str(), wx.lastError[0] ? YELLOW : L2);
  } else {
    row(T(S_WEATHER), wx.lastError[0] ? T(S_ERROR) : "–", wx.lastError[0] ? ORANGE : L2);
  }
  if (haConfigured()) row("Home Assistant", T(haStale() ? S_NOT_CONNECTED : S_CONNECTED), haStale() ? ORANGE : GREEN);
  else row(T(S_PHOTOS), fsOk ? String(photoCount()).c_str() : T(S_NO_STORAGE), L2);
  row(T(S_FIRMWARE), FW_VERSION, L2);
}
