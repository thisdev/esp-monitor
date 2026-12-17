// Weather provider: German Weather Service (DWD) via Bright Sky, https://brightsky.dev
#include "sources/weather.h"

#include <ArduinoJson.h>
#include <ESP8266HTTPClient.h>
#include <StackThunk.h>
#include <WiFiClientSecureBearSSL.h>
#include <time.h>

#include "core/config.h"
#include "i18n/i18n.h"
#include "net/ca_certs.h"
#include "net/tls_guard.h"

Weather wx;
uint32_t tlsStackMax = 0;

static const char *HOST = "api.brightsky.dev";

void weatherClear() {
  memset(&wx, 0, sizeof(wx));
}

const char *wxIconName(uint8_t i) {
  static const char *const n[] = {"unknown", "clear-day", "clear-night", "partly-cloudy-day",
                                  "partly-cloudy-night", "cloudy", "fog", "wind", "rain",
                                  "sleet", "snow", "hail", "thunderstorm"};
  return i <= WX_THUNDER ? n[i] : n[0];
}

const char *wxConditionText(uint8_t i) { return T(S_WX_UNKNOWN + (i <= WX_THUNDER ? i : 0)); }

static uint8_t iconFromStr(const char *s) {
  if (!s) return WX_UNKNOWN;
  for (uint8_t i = 1; i <= WX_THUNDER; i++)
    if (!strcmp(s, wxIconName(i))) return i;
  return WX_UNKNOWN;
}

// Bright Sky sometimes reports precipitation only in "condition" while the icon says "cloudy".
// For the display, precipitation wins.
static uint8_t mergeCondition(uint8_t icon, const char *cond) {
  if (!cond) return icon;
  if (!strcmp(cond, "rain")) return WX_RAIN;
  if (!strcmp(cond, "sleet")) return WX_SLEET;
  if (!strcmp(cond, "snow")) return WX_SNOW;
  if (!strcmp(cond, "hail")) return WX_HAIL;
  if (!strcmp(cond, "thunderstorm")) return WX_THUNDER;
  if (!strcmp(cond, "fog") && icon != WX_UNKNOWN) return WX_FOG;
  return icon;
}

static uint8_t weekday(int y, int m, int d) {  // 0 = Sunday
  static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  if (m < 3) y -= 1;
  return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7;
}

static int num2(const char *s) { return (s[0] - '0') * 10 + (s[1] - '0'); }

static String urlTz() {
  String s = cfg.tzIana;
  s.replace("/", "%2F");
  return s;
}

static String coords() {
  return String("lat=") + String(cfg.lat, 4) + "&lon=" + String(cfg.lon, 4) + "&tz=" + urlTz();
}

static BearSSL::X509List *trust = nullptr;

// Runs a GET request and hands the response stream to parse().
template <typename F>
static bool httpsGet(const String &path, F parse) {
  BearSSL::WiFiClientSecure client;
#ifdef WX_TLS_INSECURE
  client.setInsecure();
#else
  if (!trust) trust = new BearSSL::X509List(CA_CERTS);
  client.setTrustAnchors(trust);
#endif
  client.setX509Time(time(nullptr));
  client.setBufferSizes(16384, 512);
  client.setTimeout(10000);

  HTTPClient http;
  http.useHTTP10(true);  // no chunked encoding, so the stream can be parsed directly
  http.setTimeout(10000);
  http.setUserAgent("esp-monitor");
  if (!http.begin(client, HOST, 443, path, true)) {
    strlcpy(wx.lastError, T(S_CONN_FAILED), sizeof(wx.lastError));
    return false;
  }
  int code;
  {
    TlsGuard guard;  // the handshake can outlast the software watchdog
    code = http.GET();
  }
  if (code != 200) {
    if (code < 0) {
      char tls[40];
      int e = client.getLastSSLError(tls, sizeof(tls));
      snprintf(wx.lastError, sizeof(wx.lastError), "HTTP %d%s%s", code, e ? " TLS: " : "",
               e ? tls : "");
    } else {
      snprintf(wx.lastError, sizeof(wx.lastError), "HTTP %d", code);
    }
    http.end();
    return false;
  }
  bool ok = parse(http.getStream());
  tlsStackMax = max(tlsStackMax, stack_thunk_get_max_usage());
  http.end();
  return ok;
}

static bool fetchCurrent() {
  return httpsGet("/current_weather?" + coords(), [](Stream &s) {
    JsonDocument doc;
    JsonDocument filter;
    JsonObject f = filter["weather"].to<JsonObject>();
    for (const char *k : {"timestamp", "temperature", "icon", "condition", "relative_humidity",
                          "wind_speed_10", "wind_gust_speed_10", "pressure_msl"})
      f[k] = true;
    if (deserializeJson(doc, s, DeserializationOption::Filter(filter))) {
      strlcpy(wx.lastError, T(S_WX_BAD_CURRENT), sizeof(wx.lastError));
      return false;
    }
    JsonObject w = doc["weather"];
    if (w["temperature"].isNull()) return false;
    WxCurrent &c = wx.cur;
    c.t10 = lroundf(w["temperature"].as<float>() * 10);
    const char *cond = w["condition"];
    c.icon = mergeCondition(iconFromStr(w["icon"]), cond);
    strlcpy(c.condition, cond ? cond : "", sizeof(c.condition));
    c.humidity = w["relative_humidity"] | 0;
    c.wind10 = lroundf((w["wind_speed_10"] | 0.0f) * 10);
    c.gust10 = lroundf((w["wind_gust_speed_10"] | 0.0f) * 10);
    c.pressure10 = lroundf((w["pressure_msl"] | 0.0f) * 10);
    const char *ts = w["timestamp"];
    if (ts && strlen(ts) >= 16) {
      memcpy(c.time, ts + 11, 5);
      c.time[5] = 0;
    }
    c.valid = true;
    return true;
  });
}

// Icon of a day from its hours between 8:00 and 19:00
static uint8_t pickDayIcon(const uint8_t *cnt) {
  if (cnt[WX_THUNDER]) return WX_THUNDER;
  if (cnt[WX_HAIL]) return WX_HAIL;
  if (cnt[WX_SNOW] >= 2) return WX_SNOW;
  if (cnt[WX_SLEET] >= 2) return WX_SLEET;
  if (cnt[WX_RAIN] >= 2) return WX_RAIN;
  uint8_t clear = cnt[WX_CLEAR_DAY] + cnt[WX_CLEAR_NIGHT];
  uint8_t partly = cnt[WX_PARTLY_DAY] + cnt[WX_PARTLY_NIGHT];
  uint8_t cloudy = cnt[WX_CLOUDY];
  if (cnt[WX_FOG] > clear && cnt[WX_FOG] > partly && cnt[WX_FOG] > cloudy) return WX_FOG;
  if (cnt[WX_WIND] >= 3) return WX_WIND;
  if (cloudy >= partly && cloudy >= clear) return cloudy ? WX_CLOUDY : WX_UNKNOWN;
  if (partly >= clear) return WX_PARTLY_DAY;
  return WX_CLEAR_DAY;
}

static bool fetchForecast(const struct tm &now) {
  struct tm last = now;
  last.tm_mday += 5;
  last.tm_hour = 12;
  mktime(&last);
  char path[200];
  snprintf(path, sizeof(path),
           "/weather?%s&date=%04d-%02d-%02d&last_date=%04d-%02d-%02d", coords().c_str(),
           now.tm_year + 1900, now.tm_mon + 1, now.tm_mday, last.tm_year + 1900,
           last.tm_mon + 1, last.tm_mday);

  // Write into wx directly: a second buffer would take RAM that TLS needs.
  // The old data stays until a valid response (HTTP 200) arrives.
  Weather &tmp = wx;
  uint8_t counts[WX_MAX_DAYS][WX_THUNDER + 1];
  uint8_t hoursPerDay[WX_MAX_DAYS];

  bool ok = httpsGet(path, [&](Stream &s) {
    tmp.nHours = 0;
    tmp.nDays = 0;
    tmp.valid = false;
    memset(counts, 0, sizeof(counts));
    memset(hoursPerDay, 0, sizeof(hoursPerDay));
    for (auto &d : tmp.days) {
      d.tmin10 = INT16_MAX;
      d.tmax10 = INT16_MIN;
      d.pop = 0;
      d.p10 = 0;
    }
    if (!s.find("\"weather\":[")) {
      strlcpy(wx.lastError, T(S_WX_BAD_FORECAST), sizeof(wx.lastError));
      return false;
    }
    JsonDocument filter;
    for (const char *k : {"timestamp", "temperature", "icon", "condition", "precipitation",
                          "precipitation_probability", "wind_speed"})
      filter[k] = true;

    do {
      JsonDocument doc;
      if (deserializeJson(doc, s, DeserializationOption::Filter(filter))) break;
      const char *ts = doc["timestamp"];
      if (!ts || strlen(ts) < 13 || doc["temperature"].isNull()) continue;

      int y = atoi(ts), mo = num2(ts + 5), d = num2(ts + 8), h = num2(ts + 11);
      int16_t t10 = lroundf(doc["temperature"].as<float>() * 10);
      uint8_t icon = mergeCondition(iconFromStr(doc["icon"]), doc["condition"]);
      uint8_t pop = doc["precipitation_probability"].isNull()
                        ? 255
                        : (uint8_t)doc["precipitation_probability"].as<int>();
      uint16_t p10 = lroundf((doc["precipitation"] | 0.0f) * 10);

      // daily values (including the past hours of today)
      int di = -1;
      for (int i = 0; i < tmp.nDays; i++)
        if (tmp.days[i].day == d && tmp.days[i].month == mo) di = i;
      if (di < 0 && tmp.nDays < WX_MAX_DAYS) {
        di = tmp.nDays++;
        tmp.days[di].day = d;
        tmp.days[di].month = mo;
        tmp.days[di].wday = weekday(y, mo, d);
      }
      if (di >= 0) {
        WxDay &D = tmp.days[di];
        D.tmin10 = min(D.tmin10, t10);
        D.tmax10 = max(D.tmax10, t10);
        if (pop != 255) D.pop = max(D.pop, pop);
        D.p10 += p10;
        hoursPerDay[di]++;
        if (h >= 8 && h <= 19) counts[di][icon]++;
      }

      // hourly values from the current hour on
      bool future = (mo != now.tm_mon + 1 || d != now.tm_mday) || h >= now.tm_hour;
      if (future && tmp.nHours < WX_MAX_HOURS) {
        WxHour &H = tmp.hours[tmp.nHours++];
        H.day = d;
        H.month = mo;
        H.hour = h;
        H.wday = weekday(y, mo, d);
        H.t10 = t10;
        H.pop = pop;
        H.p10 = p10;
        H.icon = icon;
        H.wind = (uint8_t)min(255L, lroundf(doc["wind_speed"] | 0.0f));
      }
      yield();
    } while (s.findUntil(",", "]"));
    return tmp.nHours > 0;
  });
  if (!ok) {
    if (!wx.lastError[0]) strlcpy(wx.lastError, T(S_WX_EMPTY), sizeof(wx.lastError));
    return false;
  }

  // drop incomplete following days (e.g. only midnight)
  while (tmp.nDays > 1 && hoursPerDay[tmp.nDays - 1] < 12) tmp.nDays--;
  for (int i = 0; i < tmp.nDays; i++) {
    tmp.days[i].icon = pickDayIcon(counts[i]);
    if (tmp.days[i].icon == WX_UNKNOWN) {
      // fallback: the icon at noon
      for (int j = 0; j < tmp.nHours; j++)
        if (tmp.hours[j].day == tmp.days[i].day && tmp.hours[j].hour == 12)
          tmp.days[i].icon = tmp.hours[j].icon;
    }
  }

  return true;
}

static uint8_t severityLevel(const char *s) {
  if (!s) return 0;
  if (!strcmp(s, "extreme")) return 4;
  if (!strcmp(s, "severe")) return 3;
  if (!strcmp(s, "moderate")) return 2;
  if (!strcmp(s, "minor")) return 1;
  return 0;
}

static bool fetchAlerts() {
  // DWD warnings come in German and English
  bool de = !strcmp(cfg.lang, "de");
  const char *kEvent = de ? "event_de" : "event_en", *kHeadline = de ? "headline_de" : "headline_en";
  return httpsGet("/alerts?" + coords(), [&](Stream &s) {
    JsonDocument filter;
    JsonObject a = filter["alerts"][0].to<JsonObject>();
    for (const char *k : {"severity", kEvent, kHeadline, "expires"}) a[k] = true;
    filter["location"]["name"] = true;

    JsonDocument doc;
    if (deserializeJson(doc, s, DeserializationOption::Filter(filter))) {
      strlcpy(wx.lastError, T(S_WX_BAD_ALERTS), sizeof(wx.lastError));
      return false;
    }
    const char *name = doc["location"]["name"];
    wx.stationName[0] = 0;
    if (name) {
      for (const char *p : {"Gemeinde ", "Stadt ", "Kreis "})
        if (!strncmp(name, p, strlen(p))) name += strlen(p);
      strlcpy(wx.stationName, name, sizeof(wx.stationName));
    }

    wx.nAlerts = 0;
    for (JsonObject al : doc["alerts"].as<JsonArray>()) {
      WxAlert w;
      w.severity = severityLevel(al["severity"]);
      strlcpy(w.event, al[kEvent] | "", sizeof(w.event));
      strlcpy(w.headline, al[kHeadline] | "", sizeof(w.headline));
      w.expires[0] = 0;
      const char *ex = al["expires"];
      if (ex && strlen(ex) >= 16) {
        snprintf(w.expires, sizeof(w.expires), "%s %.5s", T(S_SUN + weekday(atoi(ex), num2(ex + 5), num2(ex + 8))),
                 ex + 11);
      }
      // sort by severity, keep at most WX_MAX_ALERTS
      int pos = wx.nAlerts;
      while (pos > 0 && wx.alerts[pos - 1].severity < w.severity) pos--;
      if (pos >= WX_MAX_ALERTS) continue;
      for (int i = min<int>(wx.nAlerts, WX_MAX_ALERTS - 1); i > pos; i--)
        wx.alerts[i] = wx.alerts[i - 1];
      wx.alerts[pos] = w;
      if (wx.nAlerts < WX_MAX_ALERTS) wx.nAlerts++;
    }
    return true;
  });
}

bool weatherFetch() {
  wx.lastError[0] = 0;
  if (!cfg.hasLoc) {
    strlcpy(wx.lastError, T(S_NO_LOCATION), sizeof(wx.lastError));
    return false;
  }
  time_t t = time(nullptr);
  if (t < 1700000000) {
    strlcpy(wx.lastError, T(S_TIME_NOT_SYNCED), sizeof(wx.lastError));
    return false;
  }
  struct tm now;
  localtime_r(&t, &now);

  bool fc = fetchForecast(now);
  char err[64];
  strlcpy(err, wx.lastError, sizeof(err));
  bool cur = fetchCurrent();
  if (!cur && fc && wx.nHours) {
    // fallback: the current hour of the forecast
    wx.cur.valid = true;
    wx.cur.t10 = wx.hours[0].t10;
    wx.cur.icon = wx.hours[0].icon;
    wx.cur.condition[0] = 0;
    wx.cur.humidity = 0;
    wx.cur.wind10 = wx.hours[0].wind * 10;
    wx.cur.gust10 = 0;
    snprintf(wx.cur.time, sizeof(wx.cur.time), "%02u:00", wx.hours[0].hour % 24u);
  }
  if (cfg.alerts) fetchAlerts();
  else wx.nAlerts = 0;

  delete trust;
  trust = nullptr;

  if (fc) {
    wx.valid = true;
    wx.updated = t;
    if (err[0] == 0 && cur) wx.lastError[0] = 0;
  } else {
    strlcpy(wx.lastError, err, sizeof(wx.lastError));
  }
  return fc;
}
