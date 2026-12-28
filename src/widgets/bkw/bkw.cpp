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
#include <WiFiClientSecureBearSSL.h>

#include "net/bufstream.h"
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
static const uint8_t MONTHS = 12;  // covers the current year, so its sum needs no request
static const int32_t UNKNOWN = -1;

// Every number is one request, in this order
enum : uint8_t { Q_TOTAL, Q_REGION, Q_MONTH = Q_REGION + REGIONS, Q_COUNT = Q_MONTH + MONTHS };

static int32_t count[Q_MONTH] = {UNKNOWN, UNKNOWN, UNKNOWN};
static_assert(sizeof(count) / sizeof(count[0]) == 3, "initialise every count with UNKNOWN");
static int32_t months[MONTHS];  // new registrations per month, 0 = the newest month
static int newest = 0;          // the newest month: year * 12 + month (0 … 11)
static uint32_t pending = 0;   // bit per request that is due
static uint32_t next = 0;      // millis() of the next request
static int refreshed = 0;       // day of the last refresh, see shifted()
static uint32_t lastOk = 0;    // millis() of the last answer
static uint8_t fails = 0;      // in a row

// Parts of the screen with new data
enum : uint8_t { D_TOTAL = 1, D_MONTHS = 2, D_ROWS = 4, D_ALL = 7 };
static uint8_t dirty = 0;

static const uint32_t PAUSE = 5000;                // between two connections: the clock stands still during one
static const uint8_t BATCH = 5;                    // requests per connection: 4 s to connect, 0.7 s for each
static const uint32_t STALE = 48 * 3600 * 1000UL;
static const uint32_t MIN_HEAP = 22000;            // a connection needs up to 20 KB

// The entries of a day appear in the following night. So a day starts at 6 o'clock here, plus up to
// an hour that differs per device: they shouldn't all ask the register at once.
static struct tm shifted(uint32_t back) {
  time_t t = time(nullptr) - 6 * 3600 - ESP.getChipId() % 3600 - back;
  struct tm l;
  localtime_r(&t, &l);
  return l;
}

// Once a day, and after a restart: the numbers are only kept in RAM
static void plan() {
  struct tm l = shifted(0);
  int day = l.tm_year * 366 + l.tm_yday;
  if (day == refreshed) return;
  refreshed = day;
  l = shifted(24 * 3600);  // on the first of a month there is nothing new in it yet
  int m = (l.tm_year + 1900) * 12 + l.tm_mon;
  if (m != newest) {
    int by = m - newest;
    for (int i = MONTHS - 1; i >= 0; i--) months[i] = newest && by > 0 && i >= by ? months[i - by] : UNKNOWN;
    newest = m;
    dirty |= D_MONTHS | D_ROWS;
  }
  pending = bit(Q_TOTAL);
  for (uint8_t i = 0; i < REGIONS; i++)
    if (region(i)[0]) pending |= bit(Q_REGION + i);
  // Registrations of the previous month may still be added or withdrawn
  for (uint8_t i = 0; i < MONTHS; i++)
    if (i < 2 || months[i] == UNKNOWN) pending |= bit(Q_MONTH + i);
}

// A day of a month as counted in newest
static void addDate(String &path, const __FlashStringHelper *op, int month, int day) {
  char b[16];
  snprintf_P(b, sizeof(b), PSTR("%02d.%02d.%04d"), day, month % 12 + 1, month / 12);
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
  if (q >= Q_MONTH) {
    // The server knows no "greater or equal": after the last day before the month
    static const uint8_t LAST[] PROGMEM = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int m = newest - (q - Q_MONTH), before = m - 1, year = before / 12;
    bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    addDate(p, F("gt"), before, pgm_read_byte(&LAST[before % 12]) + (before % 12 == 1 && leap));
    addDate(p, F("lt"), m + 1, 1);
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

// ISRG Root X1 (Let's Encrypt, RSA, valid until 2035-06-04), the root of the register's chain. All
// four anchors of net/ca_certs.h would take over 2 KB more of the scarce heap during a request.
static const char ROOT_CA[] PROGMEM = R"PEM(
-----BEGIN CERTIFICATE-----
MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw
TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh
cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4
WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu
ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY
MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc
h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+
0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U
A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW
T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH
B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC
B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv
KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn
OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn
jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw
qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI
rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV
HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq
hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL
ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ
3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK
NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5
ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur
TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC
jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc
oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq
4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA
mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d
emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=
-----END CERTIFICATE-----
)PEM";

static void store(uint8_t q, int32_t n) {
  int32_t &value = q >= Q_MONTH ? months[q - Q_MONTH] : count[q];
  if (value == n) return;
  value = n;
  dirty |= q == Q_TOTAL ? D_TOTAL : q >= Q_MONTH ? D_MONTHS | D_ROWS : D_ROWS;
}

// Up to BATCH of the pending requests over one connection. Returns the number of answers.
static uint8_t fetch() {
  static const char HOST[] = "www.marktstammdatenregister.de";
  // Resuming the TLS session saves the RSA computation: the clock stands still for a shorter time
  static BearSSL::Session session;
  BearSSL::X509List trust(ROOT_CA);
  BearSSL::WiFiClientSecure client;
  client.setTrustAnchors(&trust);
  client.setX509Time(time(nullptr));
  client.setSession(&session);
  client.setBufferSizes(16384, 512);
  client.setTimeout(8000);

  {
    TlsGuard guard;  // the handshake can outlast the software watchdog
    if (!client.connect(HOST, 443)) return 0;
  }
  BufferedIn in(client, 8000);
  uint8_t done = 0;
  while (pending && done < BATCH) {
    uint8_t q = __builtin_ctz(pending);
    // The heap is nearly used up now: nothing here allocates more than the path
    client.print(F("GET "));
    client.print(query(q));
    client.print(F(" HTTP/1.1\r\nUser-Agent: esp-monitor/" FW_VERSION "\r\nHost: "));
    client.print(HOST);
    client.print(F("\r\n\r\n"));

    // Searching for the status line skips what is left of the previous answer
    char value[13] = "";  // first the status, then the number
    if (!in.find((char *)"HTTP/1.1 ") || in.readBytes(value, 3) != 3 || strcmp(value, "200")) break;
    if (!in.find((char *)"\r\n\r\n") || !in.find((char *)"\"Total\":")) break;
    value[in.readBytes(value, sizeof(value) - 1)] = 0;
    char *end;
    long n = strtol(value, &end, 10);
    if (end == value || n < 0) break;
    // The server ignores filters it doesn't know. Should one be renamed, it would answer with the
    // number for the whole country: better no value than a wrong one.
    if (q != Q_TOTAL && n >= count[Q_TOTAL]) break;
    store(q, n);
    pending &= ~bit(q);
    done++;
  }
  return done;
}

// One connection per pass of the main loop, so the clock keeps running
static void poll() {
  if ((int32_t)(millis() - next) < 0) return;
  if (time(nullptr) < 1700000000) return;  // certificates and dates need the time
  plan();
  if (!pending) {
    next = millis() + 60000;
    return;
  }
  // Several open web connections can take this much. BearSSL calls abort() without its stack.
  if (ESP.getFreeHeap() < MIN_HEAP) {
    next = millis() + 1000;
    return;
  }
  if (!fetch()) {
    if (fails < 7) fails++;
    if (fails == 1 && count[Q_TOTAL] == UNKNOWN) dirty |= D_TOTAL;
    next = millis() + (30000UL << (fails - 1));  // 30 s … 32 min
    return;
  }
  fails = 0;
  lastOk = millis();
  next = millis() + PAUSE;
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
// XH: extra height of some displays, mostly for the bars
static const int NUMBER_Y = 78 + XH / 8;       // baseline
static const int MONTHS_Y = 106 + XH / 4;      // top of the part with the months
static const int BARS_H = 34 + XH / 3, BARS_Y = MONTHS_Y + 20 + BARS_H;  // highest bar, bottom edge
static const int ROWS_Y = BARS_Y + 29 + XH / 16;  // first baseline with three rows

static String grouped(int32_t v) {
  if (v < 0) return "–";
  String s(v);
  for (int i = (int)s.length() - 3; i > 0; i -= 3) s = s.substring(0, i) + T(S_THOUSANDS) + s.substring(i);
  return s;
}
static String added(int32_t v) { return v < 0 ? String("–") : "+" + grouped(v); }

// Up to 9,999,999 in one size: F_NUM_L is too wide for most of these numbers. F_TIME has digits of
// equal width, but no separators, so they are drawn.
static void drawTotal(bool full) {
  if (!full) tft.fillRect(0, NUMBER_Y - 38, W, 46, BG);
  String s(count[Q_TOTAL]);
  const bool comma = T(S_THOUSANDS)[0] == ',';
  const int digit = width("00", F_TIME) - width("0", F_TIME);  // a width ends at the last digit's edge
  int x = PAD - 2;
  for (int from = 0, to = (s.length() - 1) % 3 + 1; from < (int)s.length(); from = to, to += 3) {
    if (from) {
      if (comma) tft.drawWedgeLine(x + 5, NUMBER_Y - 3, x + 3, NUMBER_Y + 5, 2.6f, 1.4f, L1, BG);
      else tft.fillSmoothCircle(x + 4, NUMBER_Y - 3, 2, L1, BG);
      x += 9;
    }
    text(s.substring(from, to), x, NUMBER_Y, LEFT, L1, BG, F_TIME);
    x += digit * (to - from);
  }
  if (!full) return;
  text(TX(IN_USE), PAD, NUMBER_Y + 19, LEFT, L2, BG, F_T13);
  text("MaStR", R, NUMBER_Y + 19, RIGHT, L3, BG, F_T11);
}

// The newest month as a number, the last 12 months as bars with their initials
static void drawMonths(bool full) {
  if (!full) tft.fillRect(0, MONTHS_Y, W, ROWS_Y - 15 - MONTHS_Y, BG);
  char b[48];
  snprintf(b, sizeof(b), TX(NEW_IN), T(S_JANUARY + newest % 12));
  text(b, PAD, MONTHS_Y + 13, LEFT, L2, BG, F_T13);
  text(added(months[0]), R, MONTHS_Y + 14, RIGHT, YELLOW, BG, F_T16);

  int32_t top = 1;
  for (int32_t m : months) top = max(top, m);
  static const int BW = 13;
  for (uint8_t i = 0; i < MONTHS; i++) {
    int x = R - BW - i * (R - PAD - BW) / (MONTHS - 1);
    int h = max(2, (int)(max(months[i], (int32_t)0) * BARS_H / top));
    uint16_t col = months[i] == UNKNOWN ? CARD2 : i ? mix(YELLOW, BG, 140) : YELLOW;
    tft.fillRect(x, BARS_Y - h, BW, h, col);
    // The first character, which can have several bytes
    strlcpy(b, T(S_JANUARY + (newest - i) % 12), sizeof(b));
    uint8_t n = 1;
    while ((b[n] & 0xC0) == 0x80) n++;
    b[n] = 0;
    text(b, x + BW / 2, BARS_Y + 12, CENTER, i ? L2 : L1, BG, F_T11);
  }
}

static void row(int y, const char *label, const String &value, uint16_t colour) {
  int w = text(value, R, y, RIGHT, colour, BG, F_T16);
  int room = R - PAD - w - 10;
  const uint8_t *f = width(label, F_T16) <= room ? F_T16 : F_T13;  // long names of places
  text(fit(label, room, f), PAD, y, LEFT, L2, BG, f);
}

// This year, then the regions
static void drawRows(bool full) {
  if (!full) tft.fillRect(0, ROWS_Y - 15, W, H - ROWS_Y + 15, BG);
  int32_t sum = 0;
  for (uint8_t i = 0; i <= newest % 12 && sum != UNKNOWN; i++)
    sum = months[i] == UNKNOWN ? UNKNOWN : sum + months[i];
  const bool tight = region(0)[0] && region(1)[0];  // three rows
  const int step = tight ? 17 + XH / 16 : 20 + XH / 8;
  int y = tight ? ROWS_Y : ROWS_Y + 11;
  char b[48];
  snprintf(b, sizeof(b), TX(NEW_YEAR), newest / 12);
  row(y, b, added(sum), GREEN);
  for (uint8_t i = 0; i < REGIONS; i++) {
    const char *r = region(i);
    if (!r[0]) continue;
    if (isPostcode(r)) snprintf(b, sizeof(b), TX(POSTCODE), r);
    row(y += step, isPostcode(r) ? b : r, grouped(count[Q_REGION + i]), L1);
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
    if (full || dirty & D_MONTHS) drawMonths(full);
    if (full || dirty & D_ROWS) drawRows(full);
  } else {
    wrap(fails ? TX(OFFLINE) : TX(LOADING), 120, H / 2, 200, 22, 3, fails ? ORANGE : L2, BG, F_T16);
  }
  if (capturing()) return;
  dirty = 0;
  drawnData = data;
}

static bool available() { return count[Q_TOTAL] != UNKNOWN && millis() - lastOk < STALE; }

// ---------------------------------------------------------------- registration
REGISTER_WIDGET(.key = "bkw", .defaultOn = false, .defaultSec = 12, .draw = draw, .available = available,
                .loop = poll, .changed = changed, WIDGET_FIELDS(FIELDS));
