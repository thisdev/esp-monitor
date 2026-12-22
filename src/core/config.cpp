#include "core/config.h"

#include <EEPROM.h>

#include <memory>

#include "i18n/i18n.h"
#include "screens/screens.h"
#include "core/build_secrets.h"
#include "widgets/settings.h"

static_assert(SCR_BUILTIN_COUNT <= MAX_SCREENS, "raise MAX_SCREENS in config.h");

Config cfg;

// Layout of the emulated EEPROM: magic (4 bytes), length (2 bytes), JSON
static const uint32_t MAGIC = 0x454D4331;  // "EMC1"
static const size_t EEPROM_SIZE = 4096;

static const char *const MK_SRC[] = {"", "ls", "tg", "kraken"};

void configDefaults() {
  memset(&cfg, 0, sizeof(cfg));
  strlcpy(cfg.lang, "en", sizeof(cfg.lang));
  cfg.hasLoc = false;
  cfg.weatherMin = 20;
  cfg.alerts = true;

  strlcpy(cfg.tzPosix, "CET-1CEST,M3.5.0,M10.5.0/3", sizeof(cfg.tzPosix));
  strlcpy(cfg.tzIana, "Europe/Berlin", sizeof(cfg.tzIana));
  strlcpy(cfg.ntp, "ptbtime1.ptb.de", sizeof(cfg.ntp));  // PTB, Germany's national time institute

  for (int i = 0; i < screenCount(); i++) cfg.screens[i] = {screenAt(i).defaultOn, screenAt(i).defaultSec};

  cfg.accent = 0x3FA9F5;
  cfg.brightness = 180;
  cfg.nightEn = true;
  cfg.nightStart = 22 * 60;
  cfg.nightEnd = 7 * 60;
  cfg.nightBrightness = 15;
  cfg.nightClockOnly = true;

  cfg.haPollSec = 30;
  cfg.mkPollSec = 300;
  cfg.mkFocus = -1;
  widgetDefaults();
}

bool mkConfigured() {
  for (const MkInst &m : cfg.mk)
    if (m.src) return true;
  return false;
}

const char *adminPassword() { return cfg.adminPass[0] ? cfg.adminPass : OTA_PASS; }

bool haConfigured() {
  if (!cfg.haEn || !cfg.haUrl[0] || !cfg.haToken[0]) return false;
  for (const HaTile &t : cfg.haTiles)
    if (t.entity[0]) return true;
  return false;
}

bool configLoad() {
  configDefaults();
  EEPROM.begin(EEPROM_SIZE);
  uint32_t magic;
  uint16_t len;
  EEPROM.get(0, magic);
  EEPROM.get(4, len);
  bool ok = false;
  if (magic == MAGIC && len > 0 && len < EEPROM_SIZE - 6) {
    String json;
    json.reserve(len);
    for (uint16_t i = 0; i < len; i++) json += (char)EEPROM.read(6 + i);
    JsonDocument doc;
    if (!deserializeJson(doc, json)) {
      // Settings saved before 0.5.0 come from the German-only firmware: keep that language
      if (doc["lang"].isNull()) doc["lang"] = "de";
      // Saved before the Home Assistant switch existed: on if it was set up
      if (doc["ha_en"].isNull()) doc["ha_en"] = (doc["ha_token"] | "")[0] != 0;
      String err;
      bool reboot;
      ok = configFromJson(doc.as<JsonVariantConst>(), err, reboot);
    }
  }
  EEPROM.end();
  return ok;
}

bool configSave() {
  JsonDocument doc;
  configToJson(doc);
  doc["wifi_pass"] = cfg.wifiPass;
  doc["admin_pass"] = cfg.adminPass;
  doc["ha_token"] = cfg.haToken;
  String json;
  serializeJson(doc, json);
  if (json.length() >= EEPROM_SIZE - 6) return false;

  EEPROM.begin(EEPROM_SIZE);
  EEPROM.put(0, MAGIC);
  EEPROM.put(4, (uint16_t)json.length());
  for (size_t i = 0; i < json.length(); i++) EEPROM.write(6 + i, json[i]);
  bool ok = EEPROM.commit();
  EEPROM.end();
  return ok;
}

// Key present, even with the value null (in[k] cannot tell null from missing)
static bool hasKey(JsonVariantConst in, const char *k) {
  for (JsonPairConst p : in.as<JsonObjectConst>())
    if (!strcmp(p.key().c_str(), k)) return true;
  return false;
}

static String hexColor(uint32_t c) {
  char b[8];
  snprintf(b, sizeof(b), "#%06X", (unsigned)(c & 0xFFFFFF));
  return b;
}

static String hhmm(uint16_t m) {
  char b[12];
  snprintf(b, sizeof(b), "%02u:%02u", m / 60, m % 60);
  return b;
}

static bool parseHHMM(const char *s, uint16_t &out) {
  unsigned h, m;
  if (!s || sscanf(s, "%u:%u", &h, &m) != 2 || h > 23 || m > 59) return false;
  out = h * 60 + m;
  return true;
}

void configToJson(JsonDocument &doc) {
  doc["lang"] = cfg.lang;
  doc["loc_name"] = cfg.locName;
  if (cfg.hasLoc) {
    doc["lat"] = serialized(String(cfg.lat, 4));
    doc["lon"] = serialized(String(cfg.lon, 4));
  } else {
    doc["lat"] = nullptr;
    doc["lon"] = nullptr;
  }
  doc["weather_min"] = cfg.weatherMin;
  doc["alerts"] = cfg.alerts;
  doc["tz_posix"] = cfg.tzPosix;
  doc["tz_iana"] = cfg.tzIana;
  doc["ntp"] = cfg.ntp;
  JsonObject scr = doc["screens"].to<JsonObject>();
  for (int i = 0; i < screenCount(); i++) {
    JsonObject s = scr[screenAt(i).key].to<JsonObject>();
    s["en"] = cfg.screens[i].en;
    s["sec"] = cfg.screens[i].sec;
  }
  doc["accent"] = hexColor(cfg.accent);
  doc["brightness"] = cfg.brightness;
  doc["night_en"] = cfg.nightEn;
  doc["night_start"] = hhmm(cfg.nightStart);
  doc["night_end"] = hhmm(cfg.nightEnd);
  doc["night_brightness"] = cfg.nightBrightness;
  doc["night_clock_only"] = cfg.nightClockOnly;
  doc["wifi_ssid"] = cfg.wifiSsid;
  doc["wifi_pass_set"] = cfg.wifiPass[0] != 0;
  doc["admin_pass_set"] = cfg.adminPass[0] != 0;
  doc["ha_en"] = cfg.haEn;
  doc["ha_url"] = cfg.haUrl;
  doc["ha_token_set"] = cfg.haToken[0] != 0;  // the token itself never leaves the device
  doc["ha_poll"] = cfg.haPollSec;
  doc["ha_title"] = cfg.haTitle;
  doc["ha_home"] = cfg.haOnHome;
  JsonArray tiles = doc["ha_tiles"].to<JsonArray>();
  for (const HaTile &t : cfg.haTiles) {
    JsonObject o = tiles.add<JsonObject>();
    o["entity"] = t.entity;
    o["label"] = t.label;
  }
  doc["mk_poll"] = cfg.mkPollSec;
  doc["mk_focus"] = cfg.mkFocus;
  JsonArray mk = doc["mk"].to<JsonArray>();
  for (const MkInst &m : cfg.mk) {
    if (!m.src) continue;
    JsonObject o = mk.add<JsonObject>();
    o["src"] = MK_SRC[m.src];
    o["id"] = m.id;
    o["name"] = m.name;
  }
  widgetsToJson(doc["widgets"].to<JsonObject>());
}

static String fmt(Str s, const char *arg) {
  char b[I18N_MAX_LEN + 40];
  snprintf(b, sizeof(b), T(s), arg);
  return b;
}

template <size_t N>
static bool copyStr(JsonVariantConst v, char (&dst)[N], const char *key, String &err) {
  if (v.isNull()) return true;
  if (!v.is<const char *>()) {
    err = fmt(S_E_TEXT_EXPECTED, key);
    return false;
  }
  const char *s = v.as<const char *>();
  if (strlen(s) >= N) {
    err = fmt(S_E_TOO_LONG, key);
    return false;
  }
  strlcpy(dst, s, N);
  return true;
}

bool configFromJson(JsonVariantConst in, String &err, bool &needsReboot) {
  needsReboot = false;
  // Copy on the heap: Config is over 1 KB, the loop stack only 4 KB
  std::unique_ptr<Config> oldp(new Config(cfg));
  Config &old = *oldp;

  auto fail = [&](const String &e) {
    cfg = old;
    err = e;
    return false;
  };
#define COPY(key, field) \
  if (!copyStr(in[key], cfg.field, key, err)) return fail(err)

  if (!in["lang"].isNull()) {
    const char *l = in["lang"] | "";
    if (!i18nFind(l)) return fail(T(S_E_LANG));
    strlcpy(cfg.lang, l, sizeof(cfg.lang));
  }

  COPY("loc_name", locName);
  if (hasKey(in, "lat") || hasKey(in, "lon")) {  // null = clear the location
    JsonVariantConst la = in["lat"], lo = in["lon"];
    if (la.isNull() || lo.isNull()) {
      cfg.hasLoc = false;
    } else {
      float lat = la.as<float>(), lon = lo.as<float>();
      if (lat < -90 || lat > 90 || lon < -180 || lon > 180) return fail(T(S_E_COORDS));
      cfg.lat = lat;
      cfg.lon = lon;
      cfg.hasLoc = true;
    }
  }
  if (!in["weather_min"].isNull()) {
    int v = in["weather_min"].as<int>();
    if (v < 10 || v > 240) return fail(T(S_E_WX_INTERVAL));
    cfg.weatherMin = v;
  }
  if (!in["alerts"].isNull()) cfg.alerts = in["alerts"].as<bool>();

  COPY("tz_posix", tzPosix);
  COPY("tz_iana", tzIana);
  COPY("ntp", ntp);
  if (!cfg.ntp[0]) return fail(T(S_E_NTP));

  JsonVariantConst scr = in["screens"];
  if (!scr.isNull()) {
    for (int i = 0; i < screenCount(); i++) {
      JsonVariantConst s = scr[screenAt(i).key];
      if (s.isNull()) continue;
      if (!s["en"].isNull()) cfg.screens[i].en = s["en"].as<bool>();
      if (!s["sec"].isNull()) {
        int v = s["sec"].as<int>();
        if (v < 3 || v > 3600) return fail(T(S_E_DURATION));
        cfg.screens[i].sec = v;
      }
    }
  }

  if (!in["accent"].isNull()) {
    const char *c = in["accent"].as<const char *>();
    if (!c || c[0] != '#' || strlen(c) != 7) return fail(T(S_E_ACCENT));
    cfg.accent = strtoul(c + 1, nullptr, 16);
  }
  if (!in["brightness"].isNull()) cfg.brightness = constrain(in["brightness"].as<int>(), 0, 255);
  if (!in["night_en"].isNull()) cfg.nightEn = in["night_en"].as<bool>();
  if (!in["night_start"].isNull() && !parseHHMM(in["night_start"], cfg.nightStart)) return fail(T(S_E_NIGHT_START));
  if (!in["night_end"].isNull() && !parseHHMM(in["night_end"], cfg.nightEnd)) return fail(T(S_E_NIGHT_END));
  if (!in["night_brightness"].isNull()) cfg.nightBrightness = constrain(in["night_brightness"].as<int>(), 0, 255);
  if (!in["night_clock_only"].isNull()) cfg.nightClockOnly = in["night_clock_only"].as<bool>();

  COPY("wifi_ssid", wifiSsid);
  // Passwords only change when sent explicitly (empty string = reset to the default)
  COPY("wifi_pass", wifiPass);
  COPY("admin_pass", adminPass);
  if (cfg.adminPass[0] && strlen(cfg.adminPass) < 8) return fail(T(S_E_ADMIN_PASS));

  // Home Assistant
  if (!in["ha_en"].isNull()) cfg.haEn = in["ha_en"].as<bool>();
  COPY("ha_url", haUrl);
  {
    size_t n = strlen(cfg.haUrl);
    while (n && cfg.haUrl[n - 1] == '/') cfg.haUrl[--n] = 0;
    if (n && strncmp(cfg.haUrl, "http://", 7)) return fail(T(S_E_HA_URL));
  }
  COPY("ha_token", haToken);
  if (!in["ha_poll"].isNull()) {
    int v = in["ha_poll"].as<int>();
    if (v < 5 || v > 3600) return fail(T(S_E_HA_INTERVAL));
    cfg.haPollSec = v;
  }
  COPY("ha_title", haTitle);
  if (!in["ha_home"].isNull()) cfg.haOnHome = in["ha_home"].as<bool>();
  JsonArrayConst tiles = in["ha_tiles"];
  if (!tiles.isNull()) {
    if (tiles.size() > HA_TILES) return fail(T(S_E_HA_TILES));
    memset(cfg.haTiles, 0, sizeof(cfg.haTiles));
    int i = 0;
    for (JsonVariantConst t : tiles) {
      HaTile &d = cfg.haTiles[i++];
      if (!copyStr(t["entity"], d.entity, "entity", err)) return fail(err);
      if (!copyStr(t["label"], d.label, "label", err)) return fail(err);
      bool ok = !d.entity[0] || strchr(d.entity, '.');
      for (const char *c = d.entity; *c; c++) ok &= islower(*c) || isdigit(*c) || *c == '_' || *c == '.';
      if (!ok) return fail(fmt(S_E_HA_ENTITY, d.entity));
    }
  }

  // Markets
  if (!in["mk_poll"].isNull()) {
    int v = in["mk_poll"].as<int>();
    if (v < 60 || v > 3600) return fail(T(S_E_MK_INTERVAL));
    cfg.mkPollSec = v;
  }
  JsonArrayConst mk = in["mk"];
  if (!mk.isNull()) {
    if (mk.size() > MK_MAX) return fail(T(S_E_MK_COUNT));
    memset(cfg.mk, 0, sizeof(cfg.mk));
    int i = 0;
    for (JsonVariantConst m : mk) {
      MkInst &d = cfg.mk[i++];
      const char *src = m["src"] | "";
      for (uint8_t k = 1; k <= MK_KRAKEN; k++)
        if (!strcmp(src, MK_SRC[k])) d.src = k;
      if (!d.src) return fail(T(S_E_MK_SOURCE));
      if (!copyStr(m["id"], d.id, "id", err)) return fail(err);
      if (!copyStr(m["name"], d.name, "name", err)) return fail(err);
      size_t n = strlen(d.id);
      bool ok = n > 0;
      for (const char *c = d.id; *c; c++) ok &= d.src == MK_LS ? isdigit(*c) != 0 : (isupper(*c) || isdigit(*c));
      if (d.src == MK_TG) ok &= n == 12;
      if (d.src == MK_KRAKEN) ok &= n >= 5 && n <= 12;
      if (!ok) return fail(fmt(d.src == MK_LS ? S_E_MK_ID_LS : d.src == MK_TG ? S_E_MK_ID_TG : S_E_MK_ID_KRAKEN, d.id));
      if (!d.name[0]) strlcpy(d.name, d.id, sizeof(d.name));
    }
  }
  if (!in["mk_focus"].isNull()) {
    int v = in["mk_focus"].as<int>();
    if (v < -1 || v >= MK_MAX) return fail(T(S_E_MK_FOCUS));
    cfg.mkFocus = v;
  }
#undef COPY

  if (!widgetsFromJson(in["widgets"], err)) return fail(err);

  // Wi-Fi and the updater password take effect after a restart
  if (strcmp(old.wifiSsid, cfg.wifiSsid) || strcmp(old.wifiPass, cfg.wifiPass) || strcmp(old.adminPass, cfg.adminPass))
    needsReboot = true;
  return true;
}
