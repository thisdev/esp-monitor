// Mining watcher: hashrate, efficiency, shares, best difficulties and temperatures of miners in
// the local network that run AxeOS or a firmware with the same API (Bitaxe, NerdAxe …).
//
// One miner: a round instrument. The ring is the hashrate of the last hour, one spoke per minute, at
// the place of the minute hand of a clock; a light runs around it for every new share. Several
// miners: an overview, then the next reachable miner each time the widget appears.
// The widget only reads GET http://<miner>/api/system/info. It refuses addresses outside the local
// network, and it asks for nothing until an address is entered.
#include <ArduinoJson.h>
#include <ESP8266HTTPClient.h>
#include <ESP8266WiFi.h>

#include "net/bufstream.h"
#include "widgets/widget.h"

using namespace ui;

// ---------------------------------------------------------------- texts
// clang-format off
#define TEXTS_EN(X) \
  X(NAME, "Mining watcher") \
  X(DESC, "Hashrate, efficiency, shares and temperatures of your miners") \
  X(MINERS, "Miner addresses") \
  X(MINERS_HINT, "IP addresses of miners with AxeOS (Bitaxe, NerdAxe …) in your network, up to 6. Empty = no connection. Give the miners fixed addresses in the router.") \
  X(POLL, "Poll every") \
  X(TITLE, "Mining") \
  X(LOADING, "Connecting …") \
  X(OFFLINE, "Not reachable") \
  X(NOT_LOCAL, "Not an address in the local network") \
  X(NO_API, "No AxeOS miner at this address") \
  X(BEST, "BEST") \
  X(SESSION, "SESSION") \
  X(SHARES, "SHARES") \
  X(BLOCK, "Block found!") \
  X(ONLINE, "%d of %d online")

#define TEXTS_DE(X) \
  X(NAME, "Mining-Watcher") \
  X(DESC, "Hashrate, Effizienz, Shares und Temperaturen deiner Miner") \
  X(MINERS, "Adressen der Miner") \
  X(MINERS_HINT, "IP-Adressen von Minern mit AxeOS (Bitaxe, NerdAxe …) in deinem Netz, höchstens 6. Leer = keine Verbindung. Gib den Minern im Router feste Adressen.") \
  X(POLL, "Abfrage alle") \
  X(TITLE, "Mining") \
  X(LOADING, "Verbinde …") \
  X(OFFLINE, "Nicht erreichbar") \
  X(NOT_LOCAL, "Keine Adresse im lokalen Netz") \
  X(NO_API, "Kein AxeOS-Miner unter dieser Adresse") \
  X(BEST, "BEST") \
  X(SESSION, "SESSION") \
  X(SHARES, "SHARES") \
  X(BLOCK, "Blockfund!") \
  X(ONLINE, "%d von %d online")
// clang-format on

WIDGET_TEXTS(TEXTS_EN)
WIDGET_TRANSLATION(de, TEXTS_DE)

// ---------------------------------------------------------------- settings
static const uint8_t MAX_MINERS = 6;

// host or host:port; a pasted "http://…/" is tidied up
static bool checkAddress(char *s) {
  if (!strncmp(s, "http://", 7)) memmove(s, s + 7, strlen(s + 7) + 1);
  size_t n = strlen(s);
  while (n && (s[n - 1] == '/' || s[n - 1] == ' ')) s[--n] = 0;
  for (const char *c = s; *c; c++)
    if (!isalnum(*c) && !strchr(".-_:", *c)) return false;
  const char *colon = strchr(s, ':');
  return n && colon != s && (!colon || (atoi(colon + 1) > 0 && atoi(colon + 1) < 65536));
}

static const WidgetField FIELDS[] = {
    {.key = "miners", .type = FIELD_TEXT, .label = W_MINERS, .hint = W_MINERS_HINT, .count = MAX_MINERS, .size = 40,
     .example = "192.168.1.50", .check = checkAddress},
    {.key = "poll", .type = FIELD_NUMBER, .label = W_POLL, .min = 5, .max = 3600, .def = 15, .unit = "s"},
};

static const char *address(uint8_t i) { return settingText(FIELDS[0], i); }
static uint8_t minerCount() {
  uint8_t n = 0;  // the list is stored without gaps
  while (n < MAX_MINERS && address(n)[0]) n++;
  return n;
}

// ---------------------------------------------------------------- data
struct Miner {
  bool ok;         // there are values, and the miner answered recently
  uint8_t error;   // text id, 0 = none yet
  uint8_t fails;   // in a row
  bool block;      // has found a block
  char name[20];   // its host name
  float ghs, target;
  float watts;
  float best, session;
  uint32_t shares, rejected, uptime;
  int16_t asic, vr;  // °C, 0 = unknown
  int16_t aim;       // chip temperature the fan control aims for, 0 = fan set by hand
  uint32_t next;     // millis() of the next request
};
static Miner miners[MAX_MINERS];
static uint32_t version = 1;

// Hashrate of the last hour, one value per minute of the clock: 200 = target, 0 = none
static uint8_t history[MAX_MINERS][60];
static uint32_t minute = 0;  // of the newest value, since 1970
static uint8_t head = 0;     // its place, 0 … 59

static uint8_t level(const Miner &m) {
  return m.ok && m.target > 0 ? constrain(lroundf(m.ghs / m.target * 200), 1, 255) : 0;
}

static void record() {
  uint32_t t = time(nullptr) / 60;
  if (t != minute) {
    readTime();
    if (!timeValid) return;
    head = now.tm_min;
    // Minutes without a value (widget not in use, clock set) are gaps
    for (uint32_t k = min<uint32_t>(t - minute, 60); k-- > 0;)
      for (auto &h : history) h[(head + 60 - k) % 60] = 0;
    minute = t;
    version++;
  }
  for (uint8_t i = 0; i < MAX_MINERS; i++) history[i][head] = level(miners[i]);
}

// Newer AxeOS versions send difficulties as numbers, older ones as text ("4.29G")
static float difficulty(JsonVariantConst v) {
  if (!v.is<const char *>()) return v.as<float>();
  char *end;
  float f = strtod(v.as<const char *>(), &end);
  while (*end == ' ') end++;
  static const char SI[] = "KMGTPE";
  const char *p = *end ? strchr(SI, toupper(*end)) : nullptr;
  for (int k = p ? p - SI + 1 : 0; k > 0; k--) f *= 1000;
  return f;
}

static bool isPrivate(const IPAddress &a) {
  return a[0] == 10 || (a[0] == 172 && (a[1] & 0xF0) == 16) || (a[0] == 192 && a[1] == 168) ||
         (a[0] == 169 && a[1] == 254);
}

// Reads one miner. Returns 0 or the text id of the error.
static uint8_t request(uint8_t i, Miner &m) {
  char host[40];
  strlcpy(host, address(i), sizeof(host));
  uint16_t port = 80;
  if (char *c = strchr(host, ':')) {
    port = atoi(c + 1);
    *c = 0;
  }
  IPAddress ip;
  if (!WiFi.hostByName(host, ip, 1500)) return W_OFFLINE;
  if (!isPrivate(ip)) return W_NOT_LOCAL;

  WiFiClient client;
  HTTPClient http;
  http.useHTTP10(true);
  http.setTimeout(2000);  // also for connecting: a miner that is switched off must not stall the clock
  http.setReuse(false);
  if (!http.begin(client, ip.toString(), port, "/api/system/info")) return W_OFFLINE;
  int code = http.GET();
  if (code != 200) {
    http.end();
    return code < 0 ? W_OFFLINE : W_NO_API;
  }
  // The answer also holds the Wi-Fi name and the payout address: only these keys are kept
  JsonDocument filter, doc;
  static const char KEYS[] PROGMEM =
      "hostname hashRate hashRate_1m expectedHashrate frequency smallCoreCount asicCount power temp temp2 vrTemp "
      "temptarget pidTargetTemp autofanspeed "
      "bestDiff bestSessionDiff sharesAccepted sharesRejected uptimeSeconds blockFound";
  char keys[sizeof(KEYS)];
  strcpy_P(keys, KEYS);
  for (char *k = strtok(keys, " "); k; k = strtok(nullptr, " ")) filter[k] = true;
  DeserializationError de;
  {
    BufferedIn in(http.getStream(), 2000);
    de = deserializeJson(doc, in, DeserializationOption::Filter(filter));
  }
  http.end();
  if (de || doc[F("hashRate")].isNull()) return W_NO_API;

  strlcpy(m.name, doc[F("hostname")] | "", sizeof(m.name));
  // The average of the last minute is much steadier; older versions don't have it
  m.ghs = doc[F("hashRate_1m")].as<float>();
  if (m.ghs <= 0) m.ghs = doc[F("hashRate")].as<float>();
  m.target = doc[F("expectedHashrate")].as<float>();
  if (m.target <= 0)
    m.target = doc[F("frequency")].as<float>() * doc[F("smallCoreCount")].as<float>() * (doc[F("asicCount")] | 1) / 1000;
  m.watts = doc[F("power")].as<float>();
  m.asic = lroundf(max(doc[F("temp")].as<float>(), doc[F("temp2")].as<float>()));
  // AxeOS: temptarget, NerdQAxe: pidTargetTemp
  m.aim = doc[F("autofanspeed")].as<int>() ? max(doc[F("temptarget")].as<int>(), doc[F("pidTargetTemp")].as<int>()) : 0;
  m.vr = lroundf(doc[F("vrTemp")].as<float>());
  m.best = difficulty(doc[F("bestDiff")]);
  m.session = difficulty(doc[F("bestSessionDiff")]);
  m.shares = doc[F("sharesAccepted")].as<uint32_t>();
  m.rejected = doc[F("sharesRejected")].as<uint32_t>();
  m.uptime = doc[F("uptimeSeconds")].as<uint32_t>();
  m.block = doc[F("blockFound")].as<int>() > 0;
  return 0;
}

// One request per pass of the main loop, so the clock keeps running
static void poll() {
  uint8_t n = minerCount();
  record();
  for (uint8_t i = 0; i < n; i++) {
    Miner &m = miners[i];
    if ((int32_t)(millis() - m.next) < 0) continue;
    uint8_t e = request(i, m);
    uint32_t wait = settingNumber(FIELDS[1]) * 1000UL;
    if (!e) {
      m.ok = true;
      m.fails = 0;
    } else {
      // Keep the last values for one missed answer; ask less often while a miner is off
      if (m.fails < 255) m.fails++;
      if (m.fails > 1) {
        m.ok = false;
        wait = max<uint32_t>(wait, 60000);
      }
    }
    m.error = e;
    m.next = millis() + wait;
    version++;
    return;
  }
}

static void changed() {
  memset(miners, 0, sizeof(miners));
  memset(history, 0, sizeof(history));
  for (Miner &m : miners) m.next = millis();
  version++;
}

// ---------------------------------------------------------------- formatting
// Three significant digits: 1.31, 43.7, 525
static String digits(float v) { return decimal(v, v < 9.995f ? 2 : v < 99.95f ? 1 : 0); }

static String hashrate(float ghs, const char *&unit) {
  static const char *const UNIT[] = {"GH/s", "TH/s", "PH/s", "EH/s"};
  int k = 0;
  while (ghs >= 999.5f && k < 3) ghs /= 1000, k++;
  unit = UNIT[k];
  return digits(ghs);
}

static String bigNumber(float v) {
  static const char *const SI[] = {"", " K", " M", " G", " T", " P", " E"};
  int k = 0;
  while (v >= 999.5f && k < 6) v /= 1000, k++;
  return (k ? digits(v) : decimal(v, 0)) + SI[k];
}

static String efficiency(float watts, float ghs) { return ghs > 0 && watts > 0 ? decimal(watts * 1000 / ghs, 1) : "–"; }

static uint16_t heat(int16_t t, int16_t warm, int16_t hot) { return t >= hot ? RED : t >= warm ? ORANGE : L1; }

// Chip temperature against the target of the fan control: 5° above orange, 15° above red. AxeOS
// throttles or stops the miner above 75°, so red comes at 70° at the latest.
static uint16_t chipHeat(const Miner &m) {
  int16_t hot = m.aim > 0 ? min(m.aim + 15, 70) : 70;
  int16_t warm = m.aim > 0 ? min(m.aim + 5, hot - 3) : 65;
  return heat(m.asic, warm, hot);
}

static const char *minerName(uint8_t i) { return miners[i].name[0] ? miners[i].name : address(i); }

// ---------------------------------------------------------------- drawing
static const int R = W - PAD;
static uint16_t cool() { return c565(118, 136, 164); }  // labels
static uint16_t mint() { return c565(110, 255, 232); }  // the present
static uint16_t ghost() { return c565(24, 30, 46); }    // no value

// Values are repainted only when they changed, otherwise the screen would flicker with every
// request: each value has a slot that remembers what it shows.
static uint32_t slots[10];
static bool fullDraw;

static bool fresh(uint8_t slot, const String &s, uint16_t colour = 0) {
  uint32_t h = 2166136261u ^ colour;
  for (const char *c = s.c_str(); *c; c++) h = (h ^ (uint8_t)*c) * 16777619u;
  bool diff = fullDraw || slots[slot] != h;
  if (!capturing()) slots[slot] = h;
  return diff;
}

static void clear(int x, int y, int w, int h) {
  if (!fullDraw) tft.fillRect(x, y, w, h, BG);
}

// Colour of a value of the last hour: bright now, darker with age. Orange: under 80 % of the target.
static uint16_t ageColour(uint8_t age, uint8_t lv, bool gold) {
  if (lv < 160) return mix(ORANGE, BG, age * 2);
  if (gold) return mix(YELLOW, c565(110, 60, 10), age * 255 / 59);
  if (!age) return L1;
  static const struct {
    uint8_t age, r, g, b;
  } S[] = {{0, 110, 255, 232}, {7, 40, 225, 240}, {27, 52, 120, 255}, {44, 104, 70, 214}, {59, 52, 34, 104}};
  int i = 1;
  while (age > S[i].age) i++;
  const auto &a = S[i - 1], &b = S[i];
  return mix(c565(a.r, a.g, a.b), c565(b.r, b.g, b.b), (age - a.age) * 255 / (b.age - a.age));
}

// 0 … 1 for 60 … 105 % of the target: small changes stay visible
static float reach(uint8_t lv) { return constrain((lv / 200.0f - 0.6f) / 0.45f, 0.08f, 1.0f); }

// ---------------------------------------------------------------- ring
static const int C = 120, CY = H / 2;  // centre of the screen
static const float R0 = 91, RL = 13;  // the spokes start here, longest spoke
static uint8_t shown[60];            // levels on the display

static void spoke(uint8_t k, uint8_t lv, uint16_t col, float wide = 2.2f) {
  float a = k * (float)PI / 30, s = sinf(a), c = -cosf(a), r1 = R0 + RL * reach(lv);
  if (cap) {  // screenshot: skip what is outside this strip
    float y0 = CY + c * R0, y1 = CY + c * r1;
    if (max(y0, y1) + 4 < cap->top() || min(y0, y1) - 4 > cap->top() + cap->rows()) return;
  }
  tft.drawWedgeLine(C + s * R0, CY + c * R0, C + s * r1, CY + c * r1, wide, wide, col, BG);
}

// Dark spokes as long as the target lie below, so missing hashrate shows
static void ringSpoke(const uint8_t *h, uint8_t k, bool gold) {
  uint8_t lv = h ? h[k] : 0;
  if (!fullDraw && shown[k] > lv && shown[k] > 200) spoke(k, shown[k], BG, 3.2f);
  if (fullDraw || shown[k] != lv || !lv) spoke(k, 200, ghost());
  if (lv) spoke(k, lv, ageColour((head + 60 - k) % 60, lv, gold));
  if (!capturing()) shown[k] = lv;
}

static void ring(const uint8_t *h, bool gold) {
  for (uint8_t k = 0; k < 60; k++) ringSpoke(h, k, gold);
}

// A light runs through the hour, from the oldest minute to now
static void lap(const uint8_t *h, bool gold) {
  static const int TAIL = 3;
  for (int i = 1; i <= 60 + TAIL; i++) {
    if (uint8_t k = (head + i) % 60; i <= 60) spoke(k, h[k] ? h[k] : 200, L1);
    if (i > TAIL) ringSpoke(h, (head + i - TAIL) % 60, gold);
    delay(3);
  }
}

// ---------------------------------------------------------------- one miner
// Value and label in a corner of the screen, outside the ring
static void corner(uint8_t slot, bool right, bool bottom, const char *label, const String &v, uint16_t col,
                   const uint8_t *f = F_T16) {
  static const int CW = 37, DY = XH / 5;  // away from the round corners of higher displays
  int x = right ? SAFE_R - 1 : SAFE_L + 1;
  Align al = right ? RIGHT : LEFT;
  if (fullDraw) text(label, x, bottom ? H - 13 - DY : 20 + DY, al, cool(), BG, F_T11);
  if (!fresh(slot, v, col)) return;
  int y = bottom ? H - 28 - DY : 38 + DY;
  clear(right ? x - CW + 1 : x, y - 13, CW, 17);
  text(v, x, y, al, col, BG, width(v.c_str(), f) <= CW ? f : F_T13);
}

static void inner(uint8_t slot, int x, const char *label, const String &v, uint16_t col) {
  if (fullDraw) text(label, x, CY + 68, CENTER, cool(), BG, F_T11);
  if (!fresh(slot, v, col)) return;
  clear(x - 29, CY + 40, 58, 17);
  text(v, x, CY + 53, CENTER, col, BG, width(v.c_str(), F_T16) <= 56 ? F_T16 : F_T13);
}

static String celsius(int16_t t) { return t > 0 ? String(t) + "°" : String("–"); }

static bool lapDue = false;

static void drawMiner(uint8_t i) {
  static uint32_t lapShares;
  static uint8_t ringHead;
  const Miner &m = miners[i];
  if (!m.ok) {
    lapDue = false;
    if (!fullDraw) return;
    ring(nullptr, false);
    const uint8_t *f = width(minerName(i), F_T20) <= 150 ? F_T20 : F_T16;
    text(fit(minerName(i), 150, f), C, CY - 20, CENTER, L1, BG, f);
    wrap(widgetText(widgetLangs_, m.error ? m.error : W_LOADING), C, CY + 6, 150, 18, 3, m.error ? ORANGE : cool(), BG,
         F_T13);
    if (m.name[0]) text(address(i), C, CY + 66, CENTER, L3, BG, F_T11);
    return;
  }

  const uint8_t *h = history[i];
  if (fullDraw || ringHead != head) ring(h, m.block);
  else if (shown[head] != h[head]) ringSpoke(h, head, m.block);
  if (!capturing()) ringHead = head;

  corner(0, false, false, "ASIC", celsius(m.asic), chipHeat(m));
  corner(1, true, false, "VR", celsius(m.vr), heat(m.vr, 85, 100));
  corner(2, false, true, "J/TH", efficiency(m.watts, m.ghs), L1);
  String shares = m.shares < 10000 ? String(m.shares) : bigNumber(m.shares);
  shares.replace(" ", "");
  // Orange: the pool rejects more than 2 %
  corner(3, true, true, TX(SHARES), shares, m.rejected * 50 > m.shares + m.rejected ? ORANGE : L1,
         shares.length() > 3 ? F_T13 : F_T16);

  const char *name = m.block ? TX(BLOCK) : minerName(i);
  if (fresh(4, name)) {
    clear(C - 50, CY - 71, 100, 15);
    text(fit(name, 100, F_T13), C, CY - 60, CENTER, m.block ? YELLOW : mint(), BG, F_T13);
  }

  const char *unit;
  String v = hashrate(m.ghs, unit);
  uint16_t col = m.target > 0 && m.ghs < m.target * 0.8f ? ORANGE : L1;
  if (fresh(5, v + unit, col)) {
    // Three digits are at most 152 px wide and just fit into the ring; the cleared areas must not
    // touch the spokes, so they are narrower at the top
    auto wipe = [](int x0, int x1) {
      int a = max(x0, C - 69), b = min(x1, C + 69);
      if (b > a) clear(a, CY - 54, b - a, 12);
      if (x1 > x0) clear(x0, CY - 42, x1 - x0, 56);
    };
    const int y = CY + 2, at = v.indexOf(T(S_DECIMAL));
    String a = at < 0 ? v : v.substring(0, at), b = at < 0 ? String() : v.substring(at + 1);
    const int gap = b.length() ? 14 : 0, wa = width(a.c_str(), F_TEMP), w = wa + gap + width(b.c_str(), F_TEMP);
    const int x = C - w / 2, xb = x + wa + gap;
    // Painted over the old number, only the rest is cleared: no flicker
    const bool over = w <= 140;
    if (over) {
      wipe(C - 77, x);
      wipe(x + w, C + 77);
      wipe(x + wa, xb);
      clear(x, y + 1, w, 11);  // the old comma reaches below the digits
    } else {
      wipe(C - 77, C + 77);
    }
    text(a, x, y, LEFT, col, BG, F_TEMP, over);
    if (gap) {  // the big font has no decimal separator
      text(b, xb, y, LEFT, col, BG, F_TEMP, over);
      if (v[at] == ',') tft.drawWedgeLine(xb - 6, y - 4, xb - 10, y + 8, 3.6f, 2.2f, col, BG);
      else tft.fillSmoothCircle(xb - 6, y - 4, 4, col, BG);
    }
    clear(C - 30, CY + 14, 60, 16);
    text(unit, C, CY + 26, CENTER, cool(), BG, F_T16);
  }

  inner(6, 88, TX(BEST), bigNumber(m.best), m.block ? YELLOW : mint());
  inner(7, 151, TX(SESSION), bigNumber(m.session), L1);

  if (capturing()) return;
  if (fullDraw) {
    lapDue = true;  // once the backlight is on
  } else if (lapDue || m.shares > lapShares) {
    lap(h, m.block);
    lapDue = false;
  }
  lapShares = m.shares;
}

// ---------------------------------------------------------------- several miners
static void drawOverview(uint8_t n) {
  float ghs = 0, watts = 0, best = 0, target = 0;
  uint8_t online = 0;
  for (uint8_t i = 0; i < n; i++) {
    const Miner &m = miners[i];
    target += m.target;
    if (!m.ok) continue;
    online++;
    ghs += m.ghs;
    watts += m.watts;
    best = max(best, m.best);
  }
  lapDue = false;
  char b[40];
  const int TOP = XH / 8, NUM = 73 + XH / 5;  // offset of the title, baseline of the hashrate
  if (fullDraw) text(TX(TITLE), PAD, 24 + TOP, LEFT, mint(), BG, F_T13);
  snprintf(b, sizeof(b), TX(ONLINE), online, n);
  if (fresh(0, b)) {
    clear(90, 12 + TOP, R - 90 + 1, 17);
    text(b, R, 24 + TOP, RIGHT, online < n ? ORANGE : cool(), BG, F_T13);
  }

  const char *unit;
  String v = hashrate(ghs, unit);
  if (fresh(1, v + unit)) {
    clear(PAD - 2, NUM - 38, 112, 47);
    clear(124, NUM - 15, 34, 18);  // the unit; "BEST" is above it
    int w = text(v, PAD - 2, NUM, LEFT, L1, BG, F_NUM_L);
    text(unit, PAD + w + 3, NUM, LEFT, cool(), BG, F_T16);
  }
  auto side = [](uint8_t slot, int x, int y, const char *label, const String &v) {
    if (!fresh(slot, v)) return;
    clear(x, y - 13, R - x + 1, 17);
    int w = text(v, R, y, RIGHT, L1, BG, F_T16);
    text(label, R - w - 5, y, RIGHT, cool(), BG, F_T11);
  };
  side(2, 124, NUM - 21, TX(BEST), bigNumber(best));
  side(3, 158, NUM, "J/TH", efficiency(watts, ghs));

  // the last hour of all miners together, now on the right
  static const int BH = 20 + XH / 5, BY = NUM + 11 + BH;
  for (uint8_t age = 0; age < 60; age++) {
    uint8_t k = (head + 60 - age) % 60;
    float sum = 0;
    for (uint8_t i = 0; i < n; i++) sum += history[i][k] * miners[i].target;
    uint8_t lv = target > 0 ? min(sum / target + 0.5f, 255.0f) : 0;
    int bh = lroundf(BH * reach(lv ? lv : 200));
    int x = R - 2 - age * 7 / 2 - age / 20;
    clear(x, BY - BH, 2, BH - bh);
    tft.fillRect(x, BY - bh, 2, bh, lv ? ageColour(age, lv, false) : ghost());
  }

  // one row per miner: state, name, temperature, hashrate
  const int Y0 = BY + 8, rh = min(28 + XH / 8, (SAFE_B - Y0) / n);
  const uint8_t *f = n <= 4 ? F_T16 : F_T13;
  for (uint8_t i = 0; i < n; i++) {
    const Miner &m = miners[i];
    const char *unit = "";
    String v = m.ok ? hashrate(m.ghs, unit) + " " + unit : String("–");
    String t = m.ok && m.asic > 0 ? celsius(m.asic) : String();
    uint16_t state = m.ok ? mint() : m.error ? RED : L3;
    if (!fresh(4 + i, String(minerName(i)) + v + t, state)) continue;
    int y = Y0 + i * rh, base = y + rh / 2 + (n <= 4 ? 6 : 5);
    clear(PAD, y, R - PAD + 1, rh);
    tft.fillRect(PAD, base - 11, 3, 12, state);
    text(v, R, base, RIGHT, m.ok ? L1 : L3, BG, f);
    if (t.length()) text(t, R - (n <= 4 ? 82 : 68), base, RIGHT, chipHeat(m) == L1 ? cool() : chipHeat(m), BG, f);
    int free = t.length() ? (n <= 4 ? 122 : 104) : width(v.c_str(), f) + 10;
    text(fit(minerName(i), R - free - PAD - 12, f), PAD + 12, base, LEFT, m.ok ? L1 : cool(), BG, f);
  }
}

// ---------------------------------------------------------------- pages
// Page 0 of several miners is the overview, page k the details of miner k - 1
static uint8_t page = 255;
static uint32_t drawnVersion = 0;
static uint8_t drawnState = 0;

static uint8_t pages() {
  uint8_t n = minerCount();
  return n > 1 ? n + 1 : n;
}

static void enter() {
  uint8_t n = pages();
  // Miners that don't answer have no page of their own, the overview lists them
  do page = page < n ? page + 1 : 0;
  while (page > 0 && page < n && !miners[page - 1].ok);
  if (page >= n) page = 0;
}
static bool cycles() {  // more to show than the overview
  for (uint8_t i = 0, n = minerCount(); n > 1 && i < n; i++)
    if (miners[i].ok) return true;
  return false;
}
static bool available() { return minerCount() > 0; }

static void draw(bool full) {
  if (!full && drawnVersion == version && !lapDue) return;
  uint8_t n = minerCount(), p = page < pages() ? page : 0;
  if (!n) {
    if (full) wrap(TX(MINERS_HINT), 120, H / 2 - 40, 200, 20, 6, L2, BG, F_T13);
    return;
  }
  int one = n == 1 ? 0 : p - 1;  // -1 = overview
  // Another layout (a miner went on or off): start over
  uint8_t state = one < 0 ? 0 : miners[one].ok ? 1 : 2 + miners[one].error;
  if (!full && state != drawnState) {
    tft.fillRect(0, 0, W, H, BG);
    full = true;
  }
  fullDraw = full;
  if (one < 0) drawOverview(n);
  else drawMiner(one);
  if (capturing()) return;
  drawnVersion = version;
  drawnState = state;
}

// ---------------------------------------------------------------- registration
REGISTER_WIDGET(.key = "mining", .defaultOn = false, .defaultSec = 15, .draw = draw, .available = available,
                .enter = enter, .cycles = cycles, .loop = poll, .changed = changed, WIDGET_FIELDS(FIELDS));
