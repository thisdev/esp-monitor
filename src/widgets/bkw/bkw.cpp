// Balcony solar: how many plug-in solar devices ("Balkonkraftwerke") are registered in Germany.
//
// Source: Marktstammdatenregister (MaStR) of the Bundesnetzagentur, licence dl-de/by-2-0, so the
// screen names it. The widget asks the JSON address behind the public list of units
// (www.marktstammdatenregister.de/MaStR/Einheit/Einheiten/OeffentlicheEinheitenuebersicht) for the
// number of matches only: with pageSize=0 an answer has about 60 bytes and no data of operators.
// That address is not a documented API and may change.
//
// It asks for nothing until the widget is switched on or shown. Sent are the filters: dates and,
// if entered, the postcode or municipality.
#include <ArduinoJson.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecureBearSSL.h>

#include "net/bufstream.h"
#include "net/ca_certs.h"
#include "net/tls_guard.h"
#include "widgets/widget.h"

using namespace ui;

// ---------------------------------------------------------------- texts
// clang-format off
#define TEXTS_EN(X) \
  X(NAME, "Balcony solar") \
  X(DESC, "Plug-in solar devices in Germany, from the official register (MaStR)") \
  X(REGION, "Your region") \
  X(REGION_HINT, "Optional: up to 2 German postcodes or municipalities, e.g. 48147 or Münster. Municipalities of the same name are counted together. The entries are sent to www.marktstammdatenregister.de.") \
  X(IN_USE, "in use in Germany") \
  X(NEW_ON, "New on %s") \
  X(NEW_IN, "New in %s") \
  X(NEW_YEAR, "New in %d") \
  X(POSTCODE, "Postcode %s") \
  X(LOADING, "Loading …") \
  X(OFFLINE, "The register (MaStR) can't be reached")

#define TEXTS_DE(X) \
  X(NAME, "Balkonkraftwerke") \
  X(DESC, "Steckersolargeräte in Deutschland, aus dem Marktstammdatenregister") \
  X(REGION, "Deine Region") \
  X(REGION_HINT, "Optional: bis zu 2 Postleitzahlen oder Gemeinden, z. B. 48147 oder Münster. Gleichnamige Gemeinden werden zusammengezählt. Die Angaben gehen an www.marktstammdatenregister.de.") \
  X(IN_USE, "in Betrieb in Deutschland") \
  X(NEW_ON, "Neu am %s") \
  X(NEW_IN, "Neu im %s") \
  X(NEW_YEAR, "Neu in %d") \
  X(POSTCODE, "PLZ %s") \
  X(LOADING, "Lade Daten …") \
  X(OFFLINE, "Marktstammdatenregister nicht erreichbar")
// clang-format on

WIDGET_TEXTS(TEXTS_EN)
WIDGET_TRANSLATION(de, TEXTS_DE)

// ---------------------------------------------------------------- settings
static const uint8_t REGIONS = 2;

static bool isPostcode(const char *s) { return isdigit((uint8_t)*s); }

// A postcode or a name. Characters with a meaning in the filter (' ~) are not part of any name.
static bool checkRegion(char *s) {
  while (*s == ' ') memmove(s, s + 1, strlen(s));
  size_t n = strlen(s);
  while (n && s[n - 1] == ' ') s[--n] = 0;
  if (isPostcode(s)) return n == 5 && strspn(s, "0123456789") == 5;
  for (const char *c = s; *c; c++)
    if ((uint8_t)*c < 0x80 && !isalpha((uint8_t)*c) && !strchr(" -.,/()", *c)) return false;
  return n;
}

// All widgets share WIDGET_DATA bytes, so the inputs are short; 28 bytes fit the long names
static const WidgetField FIELDS[] = {
    {.key = "region", .type = FIELD_TEXT, .label = W_REGION, .hint = W_REGION_HINT, .count = REGIONS, .size = 28,
     .example = "48147", .check = checkRegion},
};

static const char *region(uint8_t i) { return settingText(FIELDS[0], i); }

// ---------------------------------------------------------------- data
static const uint8_t DAYS = 14;
static const uint16_t UNKNOWN_DAY = UINT16_MAX;
static const int32_t UNKNOWN = -1;

// Every number is one request, in this order
enum : uint8_t { Q_TOTAL, Q_MONTH, Q_REGION, Q_YEAR = Q_REGION + REGIONS, Q_DAY, Q_COUNT = Q_DAY + DAYS };

static int32_t count[Q_DAY] = {UNKNOWN, UNKNOWN, UNKNOWN, UNKNOWN, UNKNOWN};
static_assert(sizeof(count) / sizeof(count[0]) == 5, "initialise every count with UNKNOWN");
static uint16_t days[DAYS];    // new registrations per day, 0 = the newest day
static time_t newest = 0;      // noon of the newest day
static uint32_t pending = 0;   // bit per request that is due
static uint32_t next = 0;      // millis() of the next request
static uint32_t refreshed = 0;  // millis() of the last complete refresh
static uint32_t lastOk = 0;    // millis() of the last answer
static uint8_t fails = 0;      // in a row

// Parts of the screen with new data
enum : uint8_t { D_TOTAL = 1, D_DAYS = 2, D_ROWS = 4, D_ALL = 7 };
static uint8_t dirty = 0;

static const uint32_t PAUSE = 5000;                // between two requests: the clock stands still during one
static const uint32_t REFRESH = 6 * 3600 * 1000UL;  // the register publishes new entries once a day
static const uint32_t STALE = 48 * 3600 * 1000UL;

static struct tm localDay(time_t t) {
  struct tm l;
  localtime_r(&t, &l);
  return l;
}

// The entries of a day appear in the following night, so until the morning the day before
// yesterday is the newest complete one.
static time_t newestDay() {
  struct tm l = localDay(time(nullptr) - 6 * 3600);
  l.tm_mday--;
  l.tm_hour = 12;  // noon: a change to or from summer time can't move it to another date
  l.tm_min = l.tm_sec = 0;
  l.tm_isdst = -1;
  return mktime(&l);
}

static void plan() {
  time_t d = newestDay();
  bool moved = d / 86400 != newest / 86400;
  if (moved) {
    long by = d / 86400 - newest / 86400;
    for (int i = DAYS - 1; i >= 0; i--) days[i] = by > 0 && i >= by && newest ? days[i - by] : UNKNOWN_DAY;
    newest = d;
    dirty |= D_DAYS | D_ROWS;
  }
  if (!moved && refreshed && millis() - refreshed < REFRESH) return;
  refreshed = millis();
  pending = bit(Q_TOTAL) | bit(Q_MONTH) | bit(Q_YEAR);
  for (uint8_t i = 0; i < REGIONS; i++)
    if (region(i)[0]) pending |= bit(Q_REGION + i);
  // Registrations of the last days may still be added or withdrawn
  for (uint8_t i = 0; i < DAYS; i++)
    if (i < 3 || days[i] == UNKNOWN_DAY) pending |= bit(Q_DAY + i);
}

static void addDate(String &path, const __FlashStringHelper *op, struct tm l) {
  char b[16];
  snprintf_P(b, sizeof(b), PSTR("%02d.%02d.%04d"), l.tm_mday, l.tm_mon + 1, l.tm_year + 1900);
  path += F("~and~Registrierungsdatum%20der%20Einheit~");
  path += op;
  path += F("~%27");
  path += b;
  path += F("%27");
}

static String query(uint8_t q) {
  String p;
  p.reserve(280);
  // 2961 = "Steckerfertige Solaranlage (sog. Balkonkraftwerk)", 35 = "In Betrieb"
  p = F("/MaStR/Einheit/EinheitJson/GetErweiterteOeffentlicheEinheitStromerzeugung"
        "?page=1&pageSize=0&filter=Art%20der%20Solaranlage~eq~%272961%27");
  if (q >= Q_DAY) {
    addDate(p, F("eq"), localDay(newest - (q - Q_DAY) * 86400L));
  } else if (q == Q_MONTH || q == Q_YEAR) {
    // After the last day of the previous month or year
    struct tm l = localDay(newest);
    l.tm_mday = 0;
    if (q == Q_YEAR) l.tm_mon = 0;
    l.tm_isdst = -1;
    mktime(&l);
    addDate(p, F("gt"), l);
  } else {
    p += F("~and~Betriebs-Status~eq~%2735%27");
    if (q >= Q_REGION) {
      const char *r = region(q - Q_REGION);
      p += isPostcode(r) ? F("~and~Postleitzahl~eq~%27") : F("~and~Gemeinde~eq~%27");
      for (; *r; r++) {
        char b[4];
        snprintf_P(b, sizeof(b), isalnum((uint8_t)*r) && (uint8_t)*r < 0x80 ? PSTR("%c") : PSTR("%%%02X"), (uint8_t)*r);
        p += b;
      }
      p += F("%27");
    }
  }
  return p;
}

// Number of matches, or UNKNOWN
static int32_t request(uint8_t q) {
  // Resuming the TLS session saves the RSA computation: the clock stands still for a shorter time
  static BearSSL::Session session;
  BearSSL::X509List trust(CA_CERTS);
  BearSSL::WiFiClientSecure client;
  client.setTrustAnchors(&trust);
  client.setX509Time(time(nullptr));
  client.setSession(&session);
  client.setBufferSizes(16384, 512);
  client.setTimeout(8000);

  HTTPClient http;
  http.useHTTP10(true);
  http.setTimeout(8000);
  http.setUserAgent(F("esp-monitor/" FW_VERSION));
  if (!http.begin(client, F("www.marktstammdatenregister.de"), 443, query(q), true)) return UNKNOWN;
  int code;
  {
    TlsGuard guard;  // the handshake can outlast the software watchdog
    code = http.GET();
  }
  int32_t n = UNKNOWN;
  if (code == 200) {
    JsonDocument filter, doc;
    filter[F("Total")] = true;
    BufferedIn in(http.getStream(), 4000);
    if (!deserializeJson(doc, in, DeserializationOption::Filter(filter))) n = doc[F("Total")] | UNKNOWN;
  }
  http.end();
  // The server ignores filters it doesn't know. Should one be renamed, it would answer with the
  // number for the whole country: better no value than a wrong one.
  if (q != Q_TOTAL && n >= count[Q_TOTAL]) return UNKNOWN;
  if (q >= Q_DAY && n >= UNKNOWN_DAY) return UNKNOWN;
  return n;
}

// One request per pass of the main loop, so the clock keeps running
static void poll() {
  if ((int32_t)(millis() - next) < 0) return;
  if (time(nullptr) < 1700000000) return;  // certificates and dates need the time
  plan();
  if (!pending) {
    next = millis() + 60000;
    return;
  }
  uint8_t q = __builtin_ctz(pending);
  int32_t n = request(q);
  if (n == UNKNOWN) {
    if (fails < 7) fails++;
    if (fails == 1 && count[Q_TOTAL] == UNKNOWN) dirty |= D_TOTAL;
    next = millis() + (30000UL << (fails - 1));  // 30 s … 32 min
    return;
  }
  fails = 0;
  lastOk = millis();
  next = millis() + PAUSE;
  pending &= ~bit(q);
  if (q >= Q_DAY) {
    if (days[q - Q_DAY] != n) dirty |= D_DAYS;
    days[q - Q_DAY] = n;
  } else {
    if (count[q] != n) dirty |= q == Q_TOTAL ? D_TOTAL : D_ROWS;
    count[q] = n;
  }
}

static void changed() {
  for (uint8_t i = 0; i < REGIONS; i++) {
    count[Q_REGION + i] = UNKNOWN;
    if (region(i)[0]) pending |= bit(Q_REGION + i);
    else pending &= ~bit(Q_REGION + i);
  }
  next = millis();
  dirty |= D_ROWS;
}

// ---------------------------------------------------------------- drawing
static const int R = W - PAD;
static const int NUMBER_Y = 78;                // baseline
static const int BARS_Y = 164, BARS_H = 38;    // bottom edge, highest bar
static const int ROWS_Y = 184, ROW_H = 20;     // first baseline

static String grouped(int32_t v) {
  if (v < 0) return "–";
  String s(v);
  for (int i = (int)s.length() - 3; i > 0; i -= 3) s = s.substring(0, i) + T(S_THOUSANDS) + s.substring(i);
  return s;
}
static String added(int32_t v) { return v < 0 ? String("–") : "+" + grouped(v); }

static void drawTotal(bool full) {
  if (!full) tft.fillRect(0, 40, W, 46, BG);
  String s = grouped(count[Q_TOTAL]);
  text(s, PAD - 1, NUMBER_Y, LEFT, L1, BG, width(s.c_str(), F_NUM_L) <= R - PAD + 2 ? F_NUM_L : F_NUM_M);
  if (!full) return;
  text(TX(IN_USE), PAD, 97, LEFT, L2, BG, F_T13);
  text("MaStR", R, 97, RIGHT, L3, BG, F_T11);
}

static void drawDays(bool full) {
  if (!full) tft.fillRect(0, 106, W, BARS_Y - 106, BG);
  char b[48];
  snprintf(b, sizeof(b), TX(NEW_ON), T(S_SUNDAY + localDay(newest).tm_wday));
  text(b, PAD, 119, LEFT, L2, BG, F_T13);
  text(added(days[0] == UNKNOWN_DAY ? UNKNOWN : days[0]), R, 120, RIGHT, YELLOW, BG, F_T16);

  uint16_t top = 1;
  for (uint16_t d : days)
    if (d != UNKNOWN_DAY) top = max(top, d);
  static const int BW = 11;
  for (uint8_t i = 0; i < DAYS; i++) {
    int x = R - BW - i * (R - PAD - BW) / (DAYS - 1);
    int h = days[i] == UNKNOWN_DAY ? 2 : max(2, (int)(days[i] * (uint32_t)BARS_H / top));
    uint16_t col = days[i] == UNKNOWN_DAY ? CARD2 : i ? mix(YELLOW, BG, 140) : YELLOW;
    tft.fillRect(x, BARS_Y - h, BW, h, col);
  }
}

static void row(uint8_t i, const char *label, const String &value, uint16_t colour) {
  int y = ROWS_Y + i * ROW_H;
  int w = text(value, R, y, RIGHT, colour, BG, F_T16);
  int room = R - PAD - w - 10;
  const uint8_t *f = width(label, F_T16) <= room ? F_T16 : F_T13;  // long names of places
  text(fit(label, room, f), PAD, y, LEFT, L2, BG, f);
}

// This month, then the regions; the year fills a free line
static void drawRows(bool full) {
  if (!full) tft.fillRect(0, ROWS_Y - 15, W, H - ROWS_Y + 15, BG);
  struct tm l = localDay(newest);
  char b[48];
  uint8_t n = 0;
  snprintf(b, sizeof(b), TX(NEW_IN), T(S_JANUARY + l.tm_mon));
  row(n++, b, added(count[Q_MONTH]), GREEN);
  if (!region(REGIONS - 1)[0]) {
    snprintf(b, sizeof(b), TX(NEW_YEAR), l.tm_year + 1900);
    row(n++, b, added(count[Q_YEAR]), GREEN);
  }
  for (uint8_t i = 0; i < REGIONS; i++) {
    const char *r = region(i);
    if (!r[0]) continue;
    if (isPostcode(r)) snprintf(b, sizeof(b), TX(POSTCODE), r);
    row(n++, isPostcode(r) ? b : r, grouped(count[Q_REGION + i]), L1);
  }
}

static void draw(bool full) {
  static bool drawnData = false;
  if (!full && !dirty) return;
  bool data = count[Q_TOTAL] != UNKNOWN;
  if (!full && (data != drawnData || !data)) {  // the first number replaces the message
    tft.fillRect(0, 0, W, H, BG);
    full = true;
  }
  if (full) title(TX(NAME));
  if (data) {
    if (full || dirty & D_TOTAL) drawTotal(full);
    if (full || dirty & D_DAYS) drawDays(full);
    if (full || dirty & D_ROWS) drawRows(full);
  } else {
    wrap(fails ? TX(OFFLINE) : TX(LOADING), 120, 120, 200, 22, 3, fails ? ORANGE : L2, BG, F_T16);
  }
  if (capturing()) return;
  dirty = 0;
  drawnData = data;
}

static bool available() { return count[Q_TOTAL] != UNKNOWN && millis() - lastOk < STALE; }

// ---------------------------------------------------------------- registration
REGISTER_WIDGET(.key = "bkw", .defaultOn = false, .defaultSec = 12, .draw = draw, .available = available,
                .loop = poll, .changed = changed, WIDGET_FIELDS(FIELDS));
