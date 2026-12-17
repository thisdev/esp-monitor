#include "sources/ha.h"

#include "i18n/i18n.h"
#include "net/bufstream.h"

#include <ArduinoJson.h>
#include <ESP8266HTTPClient.h>
#include <ESP8266WiFi.h>
#include <time.h>

HaState ha;

void haClear() {
  memset(ha.v, 0, sizeof(ha.v));
  ha.lastOkMs = 0;
  ha.updated = 0;
  ha.error[0] = 0;
  ha.version++;
}

bool haStale() {
  if (!ha.lastOkMs) return true;
  return millis() - ha.lastOkMs > cfg.haPollSec * 3000UL + 30000UL;
}

// GET <url><path> with the token. Returns the HTTP status (< 0: connection error).
static int haGet(HTTPClient &http, WiFiClient &client, const String &path) {
  http.useHTTP10(true);  // no chunked response, so the stream can be parsed directly
  http.setTimeout(4000);
  http.setReuse(false);
  if (!http.begin(client, String(cfg.haUrl) + path)) return HTTPC_ERROR_CONNECTION_FAILED;
  http.addHeader("Authorization", String("Bearer ") + cfg.haToken);
  http.addHeader("Accept", "application/json");
  return http.GET();
}

static void setError(const char *msg, int code = 0) {
  if (code) snprintf(ha.error, sizeof(ha.error), "%s (%d)", msg, code);
  else strlcpy(ha.error, msg, sizeof(ha.error));
}

static const char *codeMessage(int code) {
  if (code == 401) return T(S_HA_TOKEN_INVALID);
  if (code == 403) return T(S_HA_DENIED);
  if (code < 0) return T(S_HA_UNREACHABLE);
  return T(S_HA_ERROR);
}

bool haPoll() {
  if (!haConfigured()) {
    setError(T(S_HA_NOT_SET_UP));
    return false;
  }
  WiFiClient client;
  bool anyOk = false, changed = false;
  char err[80] = "";

  JsonDocument filter;
  filter["state"] = true;
  JsonObject fa = filter["attributes"].to<JsonObject>();
  fa["unit_of_measurement"] = true;
  fa["friendly_name"] = true;
  fa["device_class"] = true;

  for (int i = 0; i < HA_TILES; i++) {
    const HaTile &t = cfg.haTiles[i];
    HaVal &v = ha.v[i];
    if (!t.entity[0]) {
      if (v.valid || v.missing) changed = true;
      memset(&v, 0, sizeof(v));
      continue;
    }
    HTTPClient http;
    int code = haGet(http, client, String("/api/states/") + t.entity);
    if (code == 200) {
      JsonDocument doc;
      BufferedIn in(http.getStream(), 4000);
      DeserializationError de = deserializeJson(doc, in, DeserializationOption::Filter(filter),
                                                DeserializationOption::NestingLimit(30));
      if (de) {
        snprintf(err, sizeof(err), T(S_HA_BAD_RESPONSE), t.entity);
      } else {
        HaVal n = {};
        n.valid = true;
        strlcpy(n.state, doc["state"] | "", sizeof(n.state));
        strlcpy(n.unit, doc["attributes"]["unit_of_measurement"] | "", sizeof(n.unit));
        strlcpy(n.name, doc["attributes"]["friendly_name"] | "", sizeof(n.name));
        strlcpy(n.dclass, doc["attributes"]["device_class"] | "", sizeof(n.dclass));
        if (memcmp(&n, &v, sizeof(n))) {
          v = n;
          changed = true;
        }
        anyOk = true;
      }
    } else if (code == 404) {
      if (!v.missing || v.valid) changed = true;
      memset(&v, 0, sizeof(v));
      v.missing = true;
      anyOk = true;  // the connection works, only the entity is missing
      snprintf(err, sizeof(err), T(S_HA_NOT_FOUND), t.entity);
    } else {
      http.end();
      setError(codeMessage(code), code > 0 ? code : 0);
      // on connection or login errors, do not wait for five more timeouts
      if (changed) ha.version++;
      return false;
    }
    http.end();
    yield();
  }
  if (anyOk) {
    ha.lastOkMs = millis();
    ha.updated = time(nullptr);
  }
  strlcpy(ha.error, err, sizeof(ha.error));
  if (changed) ha.version++;
  return anyOk;
}

int haForEachEntity(const std::function<void(const char *, const char *, const char *, const char *)> &fn,
                    String &errOut) {
  if (!cfg.haUrl[0] || !cfg.haToken[0]) {
    errOut = T(S_HA_SAVE_FIRST);
    return -1;
  }
  WiFiClient client;
  HTTPClient http;
  int code = haGet(http, client, "/api/states");
  if (code != 200) {
    errOut = codeMessage(code);
    if (code > 0) errOut += " (" + String(code) + ")";
    http.end();
    return -1;
  }
  JsonDocument filter;
  filter["entity_id"] = true;
  filter["state"] = true;
  JsonObject fa = filter["attributes"].to<JsonObject>();
  fa["unit_of_measurement"] = true;
  fa["friendly_name"] = true;

  // The list can be several hundred KB: read it element by element
  BufferedIn s(http.getStream(), 4000);
  s.setTimeout(4000);
  int n = 0;
  if (s.find("[")) {
    do {
      JsonDocument doc;
      if (deserializeJson(doc, s, DeserializationOption::Filter(filter),
                          DeserializationOption::NestingLimit(30)))
        break;
      const char *id = doc["entity_id"] | "";
      if (id[0]) {
        fn(id, doc["attributes"]["friendly_name"] | "", doc["state"] | "",
           doc["attributes"]["unit_of_measurement"] | "");
        n++;
      }
      yield();
    } while (s.findUntil(",", "]"));
  }
  http.end();
  return n;
}

const char *haLabel(int i) {
  if (cfg.haTiles[i].label[0]) return cfg.haTiles[i].label;
  if (ha.v[i].name[0]) return ha.v[i].name;
  const char *dot = strchr(cfg.haTiles[i].entity, '.');
  return dot ? dot + 1 : cfg.haTiles[i].entity;
}

static bool is(const char *a, const char *b) { return !strcmp(a, b); }

HaKind haFormat(const HaVal &v, char *val, size_t vl, char *unit, size_t ul) {
  unit[0] = 0;
  if (v.missing) {
    strlcpy(val, T(S_HA_MISSING), vl);
    return HA_UNAVAIL;
  }
  if (!v.valid) {
    strlcpy(val, "...", vl);
    return HA_UNAVAIL;
  }
  const char *s = v.state, *dc = v.dclass;
  if (is(s, "unavailable")) {
    strlcpy(val, T(S_HA_UNAVAILABLE), vl);
    return HA_UNAVAIL;
  }
  if (is(s, "unknown") || !s[0]) {
    strlcpy(val, "-", vl);
    return HA_UNAVAIL;
  }

  // number: at most one decimal, none from 100 on; decimal separator of the language
  char *end;
  double d = strtod(s, &end);
  if (end != s && *end == 0) {
    bool hasDot = strchr(s, '.') != nullptr;
    if (!hasDot) snprintf(val, vl, "%s", s);
    else if (fabs(d) >= 100) snprintf(val, vl, "%.0f", d);
    else snprintf(val, vl, "%.1f", d);
    char sep = T(S_DECIMAL)[0];
    for (char *p = val; *p; p++)
      if (*p == '.') *p = sep;
    if (!strncmp(val, "-0", 2) && strtod(val + 1, nullptr) == 0 && !strpbrk(val + 3, "123456789")) memmove(val, val + 1, strlen(val));
    strlcpy(unit, v.unit, ul);
    return HA_PLAIN;
  }

  // translate states
  struct Map {
    const char *from;
    Str to;
    HaKind kind;
  };
  bool opening = is(dc, "door") || is(dc, "window") || is(dc, "garage_door") || is(dc, "opening");
  bool motion = is(dc, "motion") || is(dc, "occupancy") || is(dc, "presence");
  if (is(s, "on") || is(s, "off")) {
    bool on = is(s, "on");
    // text for on / off; warn: "on" is a state that should stand out
    auto pick = [&](Str a, Str b, bool warn) {
      strlcpy(val, T(on ? a : b), vl);
      return on ? (warn ? HA_ALERT : HA_ACTIVE) : HA_PLAIN;
    };
    if (opening || is(dc, "lock")) return pick(S_ST_OPEN, S_ST_CLOSED, true);
    if (motion) return pick(S_ST_MOTION, S_ST_CALM, false);
    if (is(dc, "moisture")) return pick(S_ST_WET, S_ST_DRY, true);
    if (is(dc, "battery")) return pick(S_ST_LOW, S_ST_OK, true);
    if (is(dc, "connectivity")) return pick(S_ST_ONLINE, S_ST_OFFLINE, false);
    if (is(dc, "problem") || is(dc, "smoke") || is(dc, "gas") || is(dc, "safety")) return pick(S_ST_ALARM, S_ST_OK, true);
    return pick(S_ST_ON, S_ST_OFF, false);
  }
  static const Map MAP[] = {
      {"locked", S_ST_LOCKED, HA_PLAIN},         {"unlocked", S_ST_UNLOCKED, HA_ALERT},
      {"jammed", S_ST_JAMMED, HA_ALERT},         {"open", S_ST_OPEN, HA_ACTIVE},
      {"closed", S_ST_CLOSED, HA_PLAIN},         {"opening", S_ST_OPENING, HA_ACTIVE},
      {"closing", S_ST_CLOSING, HA_ACTIVE},      {"home", S_ST_HOME, HA_ACTIVE},
      {"not_home", S_ST_AWAY, HA_PLAIN},         {"heat", S_ST_HEAT, HA_ACTIVE},
      {"cool", S_ST_COOL, HA_ACTIVE},            {"heat_cool", S_ST_AUTO, HA_ACTIVE},
      {"auto", S_ST_AUTO, HA_ACTIVE},            {"idle", S_ST_IDLE, HA_PLAIN},
      {"playing", S_ST_PLAYING, HA_ACTIVE},      {"paused", S_ST_PAUSED, HA_PLAIN},
      {"standby", S_ST_STANDBY, HA_PLAIN},       {"armed_away", S_ST_ARMED, HA_ACTIVE},
      {"armed_home", S_ST_ARMED_HOME, HA_ACTIVE}, {"disarmed", S_ST_DISARMED, HA_PLAIN},
      {"triggered", S_ST_ALARM, HA_ALERT},       {"above_horizon", S_ST_DAY, HA_PLAIN},
      {"below_horizon", S_ST_NIGHT, HA_PLAIN},
  };
  for (const Map &m : MAP)
    if (is(s, m.from)) {
      strlcpy(val, T(m.to), vl);
      return m.kind;
    }
  strlcpy(val, s, vl);
  if (val[0] >= 'a' && val[0] <= 'z') val[0] -= 32;
  return HA_PLAIN;
}
