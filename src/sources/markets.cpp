#include "sources/markets.h"

#include <ArduinoJson.h>
#include <ESP8266HTTPClient.h>
#include <StackThunk.h>
#include <WiFiClientSecureBearSSL.h>

#include <umm_malloc/umm_heap_select.h>

#include "i18n/i18n.h"
#include "net/bufstream.h"
#include "net/ca_certs.h"
#include "net/ca_markets.h"
#include "net/tls_guard.h"
#include "sources/weather.h"  // tlsStackMax

MkState mk[MK_MAX];
uint32_t mkVersion = 1;

static uint32_t *store = nullptr;
static uint8_t cursor = 0;
static bool active = false, requested = true;
static uint32_t nextRound = 0, nextStep = 0;

static const char *LS_HOST = "www.ls-tc.de";
static const char *TG_HOST = "www.tradegatebsx.com";
static const char *KR_HOST = "api.kraken.com";

// ------------------------------------------------------------------------------- history
// Values as the deviation from the base in 1/20000 (0.005 %), range ±163 %. The memory is in the
// IRAM heap, which only allows 32-bit access, so always read and write whole words.
static const int16_t EMPTY = INT16_MIN;

float mkAt(const MkState &m, int k) {
  if (!m.q || k < 0 || k >= MK_N) return NAN;
  uint32_t w = m.q[k >> 1];
  int16_t s = (k & 1) ? (int16_t)(w >> 16) : (int16_t)(w & 0xFFFF);
  return s == EMPTY ? NAN : m.base * (1.0f + s / 20000.0f);
}

static void put(MkState &m, int k, float v) {
  if (!m.q || k < 0 || k >= MK_N) return;
  int16_t s = EMPTY;
  if (!isnan(v) && m.base > 0) s = (int16_t)constrain(lroundf((v / m.base - 1.0f) * 20000.0f), -32767L, 32767L);
  uint32_t w = m.q[k >> 1];
  if (k & 1) w = (w & 0x0000FFFFu) | ((uint32_t)(uint16_t)s << 16);
  else w = (w & 0xFFFF0000u) | (uint16_t)s;
  m.q[k >> 1] = w;
}

static void clearSeries(MkState &m) {
  if (m.q)
    for (int k = 0; k < MK_N / 2; k++) m.q[k] = 0x80008000u;
}

// ------------------------------------------------------------------------------- management
static void reset(int i) {
  uint32_t *q = mk[i].q;
  memset(&mk[i], 0, sizeof(MkState));
  mk[i].q = q;
  clearSeries(mk[i]);
}

void mkBegin() {
  if (!store) {
    // 1.1 KB in the IRAM heap; BearSSL still needs 17.3 KB there for its buffers
    const size_t sz = MK_MAX * MK_N / 2 * sizeof(uint32_t);
    {
      HeapSelectIram iram;
      store = (uint32_t *)malloc(sz);
    }
    if (!store) store = (uint32_t *)malloc(sz);
    for (int i = 0; i < MK_MAX; i++) mk[i].q = store ? store + i * (MK_N / 2) : nullptr;
  }
  mkClear();
}

void mkClear() {
  for (int i = 0; i < MK_MAX; i++) reset(i);
  mkVersion++;
  mkRequest();
}

void mkRequest() {
  requested = true;
  active = false;
}

int mkCount() {
  int n = 0;
  for (const MkInst &m : cfg.mk)
    if (m.src) n++;
  return n;
}

float mkChange(int i) {
  const MkState &m = mk[i];
  if (!m.valid || !(m.ref > 0)) return NAN;
  return (m.last - m.ref) / m.ref * 100.0f;
}

const char *mkSourceName(uint8_t src) {
  switch (src) {
    case MK_LS: return "L&S";
    case MK_TG: return "Tradegate";
    case MK_KRAKEN: return "Kraken";
  }
  return "";
}

const char *mkCurrencySign(const char *cur) {
  if (!strcmp(cur, "EUR")) return "€";
  if (!strcmp(cur, "USD")) return "$";
  if (!strcmp(cur, "GBP")) return "£";
  return cur;
}

void mkFormat(float v, char *buf, size_t n, bool sign) {
  if (isnan(v)) {
    strlcpy(buf, "–", n);
    return;
  }
  float a = fabsf(v);
  int dec = a >= 10000 ? 0 : a >= 1 ? 2 : a >= 0.01f ? 4 : 6;
  char raw[24];
  snprintf(raw, sizeof(raw), "%.*f", dec, a);
  const char *dot = strchr(raw, '.');
  int il = dot ? dot - raw : strlen(raw);
  size_t o = 0;
  auto put = [&](const char *s) {
    while (*s && o + 1 < n) buf[o++] = *s++;
  };
  char thousands[4], decimal[4];
  strlcpy(thousands, T(S_THOUSANDS), sizeof(thousands));
  strlcpy(decimal, T(S_DECIMAL), sizeof(decimal));
  if (v < 0 && (a >= 0.5f * powf(10, -dec))) put("−");
  else if (sign && v > 0) put("+");
  for (int k = 0; k < il; k++) {
    if (k && (il - k) % 3 == 0) put(thousands);
    char d[2] = {raw[k], 0};
    put(d);
  }
  if (dot) {
    put(decimal);
    put(dot + 1);
  }
  buf[o] = 0;
}

// local time minus UTC in seconds
static long tzOffset(time_t t) {
  struct tm g, l;
  gmtime_r(&t, &g);
  localtime_r(&t, &l);
  long off = (l.tm_hour - g.tm_hour) * 3600L + (l.tm_min - g.tm_min) * 60L;
  if (l.tm_yday != g.tm_yday) off += (l.tm_year > g.tm_year || l.tm_yday > g.tm_yday) ? 86400 : -86400;
  return off;
}

// ------------------------------------------------------------------------------- JSON bits
static int skipWs(Stream &s) {
  int c;
  while ((c = s.peek()) == ' ' || c == '\n' || c == '\r' || c == '\t') s.read();
  return c;
}

static bool expect(Stream &s, char ch) {
  if (skipWs(s) != ch) return false;
  s.read();
  return true;
}

// number, also in quotes (Kraken sends prices as strings)
static bool readNum(Stream &s, double &out) {
  int c = skipWs(s);
  bool q = c == '"';
  if (q) s.read();
  char b[24];
  size_t n = 0;
  while ((c = s.peek()) >= 0 && (isdigit(c) || c == '.' || c == '-' || c == '+' || c == 'e' || c == 'E')) {
    if (n < sizeof(b) - 1) b[n++] = c;
    s.read();
  }
  b[n] = 0;
  if (q && s.peek() == '"') s.read();
  if (!n) return false;
  out = strtod(b, nullptr);
  return true;
}

// result of a fetch, taken over only on success
struct Parsed {
  float v[MK_N];
  float last = NAN, ref = NAN, hi = -INFINITY, lo = INFINITY;
  time_t t0 = 0, t1 = 0, quoteTime = 0;
  int count = 0;
  Parsed() {
    for (float &x : v) x = NAN;
  }
  void add(float px) {
    if (!(px > 0)) return;
    last = px;
    hi = max(hi, px);
    lo = min(lo, px);
    count++;
  }
};

// fill gaps between the first and last points with the previous value
static void fillGaps(float *v) {
  float prev = NAN;
  int lastIdx = -1;
  for (int k = 0; k < MK_N; k++)
    if (!isnan(v[k])) lastIdx = k;
  for (int k = 0; k <= lastIdx; k++) {
    if (isnan(v[k])) v[k] = prev;
    else prev = v[k];
  }
}

// ------------------------------------------------------------------------------- fetch
template <typename F>
static bool httpsGet(const char *host, const String &path, const char *pem, char *err, size_t errLen, F parse) {
  BearSSL::X509List trust(pem);
  BearSSL::WiFiClientSecure client;
  client.setTrustAnchors(&trust);
  client.setX509Time(time(nullptr));
  client.setBufferSizes(16384, 512);
  client.setTimeout(8000);

  HTTPClient http;
  http.useHTTP10(true);
  http.setTimeout(8000);
  http.setUserAgent("esp-monitor/" FW_VERSION);
  if (!http.begin(client, host, 443, path, true)) {
    strlcpy(err, T(S_CONN_FAILED), errLen);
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
      if (e) snprintf(err, errLen, "TLS: %s", tls);
      else snprintf(err, errLen, T(S_MK_UNREACHABLE), host);
    } else {
      snprintf(err, errLen, "HTTP %d", code);
    }
    http.end();
    return false;
  }
  BufferedIn in(http.getStream(), 8000);
  bool ok = parse(in);
  tlsStackMax = max(tlsStackMax, stack_thunk_get_max_usage());
  http.end();
  return ok;
}

// L&S: intraday history of the trading day. Timestamps are local time encoded as UTC.
static bool fetchLs(const MkInst &in, Parsed &p, char *err, size_t errLen) {
  String path = String("/_rpc/json/instrument/chart/dataForInstrument?container=c&instrumentId=") + in.id +
                "&marketId=1&quotetype=mid&series=intraday&type=&localeId=2";
  return httpsGet(LS_HOST, path, CA_CERTS, err, errLen, [&](Stream &s) {
    if (s.findUntil((char *)"\"plotlines\":[", (char *)"\"series\"")) {
      char b[400];
      size_t n = s.readBytesUntil(']', b, sizeof(b) - 1);
      b[n] = 0;
      const char *v = strstr(b, "\"value\":");
      if (v) p.ref = atof(v + 8);
    }
    if (!s.find((char *)"\"data\":[")) {
      strlcpy(err, T(S_MK_NO_DATA), errLen);
      return false;
    }
    long off = tzOffset(time(nullptr));
    time_t w0 = 0, w1 = 0;
    for (;;) {
      int c = skipWs(s);
      if (c == ',') {
        s.read();
        continue;
      }
      if (c != '[') break;
      s.read();
      double ms, px;
      if (!readNum(s, ms) || !expect(s, ',') || !readNum(s, px) || !expect(s, ']')) break;
      time_t wall = (time_t)(ms / 1000);
      if (!p.count) {  // axis: 7:00 to 23:00 of the trading day
        time_t day = wall - wall % 86400;
        w0 = min(wall, day + 7 * 3600);
        w1 = day + 23 * 3600;
        p.t0 = w0 - off;
        p.t1 = w1 - off;
      }
      int b = constrain((long)((wall - w0) * MK_N / (w1 - w0)), 0L, (long)MK_N - 1);
      p.v[b] = px;
      p.add(px);
      p.quoteTime = wall - off;
    }
    if (!p.count) {
      strlcpy(err, T(S_MK_NO_DATA_ID), errLen);
      return false;
    }
    if (!(p.ref > 0)) p.ref = p.v[0] > 0 ? p.v[0] : p.last;
    return true;
  });
}

// Kraken: 15-minute candles of the last 24 hours
static bool fetchKraken(const MkInst &in, Parsed &p, char *err, size_t errLen) {
  time_t now = time(nullptr);
  p.t0 = (now / 900) * 900 - (MK_N - 1) * 900;
  p.t1 = p.t0 + MK_N * 900;
  String path = String("/0/public/OHLC?pair=") + in.id + "&interval=15&since=" + String((uint32_t)(p.t0 - 900));
  return httpsGet(KR_HOST, path, CA_KRAKEN, err, errLen, [&](Stream &s) {
    if (s.find((char *)"\"error\":[")) {
      char b[80];
      size_t n = s.readBytesUntil(']', b, sizeof(b) - 1);
      b[n] = 0;
      if (strchr(b, '"')) {
        snprintf(err, errLen, "Kraken: %s", strstr(b, "Unknown") ? T(S_MK_PAIR_UNKNOWN) : b);
        return false;
      }
    }
    if (!s.find((char *)"\"result\":{") || !s.find((char *)":[")) {
      strlcpy(err, T(S_MK_NO_DATA), errLen);
      return false;
    }
    for (;;) {
      int c = skipWs(s);
      if (c == ',') {
        s.read();
        continue;
      }
      if (c != '[') break;
      s.read();
      double t, o, h, l, cl, x;
      if (!readNum(s, t) || !expect(s, ',') || !readNum(s, o) || !expect(s, ',') || !readNum(s, h) ||
          !expect(s, ',') || !readNum(s, l) || !expect(s, ',') || !readNum(s, cl))
        break;
      while (expect(s, ',') && readNum(s, x)) {}  // vwap, volume, count
      if (!expect(s, ']')) break;
      long b = ((time_t)t - p.t0) / 900;
      if (b < 0 || b >= MK_N) continue;
      if (!p.count) p.ref = o;
      p.v[b] = cl;
      p.add(cl);
      p.hi = max(p.hi, (float)h);
      p.lo = min(p.lo, (float)l);
    }
    if (!p.count) {
      strlcpy(err, T(S_MK_NO_DATA), errLen);
      return false;
    }
    p.quoteTime = now;
    return true;
  });
}

static float tgNum(JsonVariantConst v) {
  if (v.is<float>()) return v.as<float>();
  const char *s = v | "";
  char b[24];
  size_t o = 0;
  bool comma = strchr(s, ',') != nullptr;
  for (; *s && o < sizeof(b) - 1; s++) {
    if (*s == '.' && comma) continue;  // thousands separator
    b[o++] = *s == ',' ? '.' : *s;
  }
  b[o] = 0;
  return o ? atof(b) : NAN;
}

// Tradegate: only the current price; the history is built from our own polls.
static bool fetchTg(const MkInst &in, Parsed &p, char *err, size_t errLen) {
  String path = String("/refresh.php?isin=") + in.id;
  return httpsGet(TG_HOST, path, CA_TRADEGATE, err, errLen, [&](Stream &s) {
    JsonDocument d;
    if (deserializeJson(d, s)) {
      strlcpy(err, T(S_MK_BAD_ISIN), errLen);
      return false;
    }
    float last = tgNum(d["last"]), bid = tgNum(d["bid"]), ask = tgNum(d["ask"]);
    if (!(last > 0)) last = (bid > 0 && ask > 0) ? (bid + ask) / 2 : NAN;
    if (!(last > 0)) {
      strlcpy(err, T(S_MK_NO_PRICE_ISIN), errLen);
      return false;
    }
    p.last = last;
    p.ref = tgNum(d["close"]);
    p.hi = tgNum(d["high"]);
    p.lo = tgNum(d["low"]);
    p.count = 1;
    return true;
  });
}

static void fetch(int i) {
  const MkInst &in = cfg.mk[i];
  MkState &m = mk[i];
  std::unique_ptr<Parsed> p(new Parsed());  // 400 bytes, not on the stack
  char err[sizeof(m.err)] = "";
  bool ok = false;
  switch (in.src) {
    case MK_LS: ok = fetchLs(in, *p, err, sizeof(err)); break;
    case MK_KRAKEN: ok = fetchKraken(in, *p, err, sizeof(err)); break;
    case MK_TG: ok = fetchTg(in, *p, err, sizeof(err)); break;
  }
  if (!ok) {
    if (strcmp(m.err, err)) mkVersion++;
    strlcpy(m.err, err, sizeof(m.err));
    return;
  }
  time_t now = time(nullptr);
  if (in.src == MK_TG) {
    // trading hours 8:00 to 22:00; at the weekend Friday's history stays
    struct tm lt;
    localtime_r(&now, &lt);
    time_t mid = now - (lt.tm_hour * 3600 + lt.tm_min * 60 + lt.tm_sec);
    bool weekday = lt.tm_wday >= 1 && lt.tm_wday <= 5;
    if (!m.t0 || !(m.base > 0) || (weekday && lt.tm_hour >= 8 && m.t0 != mid + 8 * 3600)) {
      m.t0 = mid + 8 * 3600;
      m.t1 = mid + 22 * 3600;
      m.base = p->last;
      clearSeries(m);
    }
    if (now >= m.t0 && now < m.t1) {
      int b = (now - m.t0) * MK_N / (m.t1 - m.t0);
      // fill the gap since our last value with this one
      int k = b - 1;
      while (k >= 0 && isnan(mkAt(m, k))) k--;
      float prev = k >= 0 ? mkAt(m, k) : NAN;
      for (int j = k + 1; j < b && k >= 0; j++) put(m, j, prev);
      put(m, b, p->last);
    }
    m.quoteTime = now;
  } else {
    m.t0 = p->t0;
    m.t1 = p->t1;
    fillGaps(p->v);
    m.base = p->ref > 0 ? p->ref : p->last;
    for (int k = 0; k < MK_N; k++) put(m, k, p->v[k]);
    m.quoteTime = p->quoteTime;
  }
  m.last = p->last;
  m.ref = p->ref > 0 ? p->ref : p->last;
  m.hi = p->hi > 0 ? p->hi : NAN;
  m.lo = p->lo > 0 && p->lo < INFINITY ? p->lo : NAN;
  const char *id = in.id;
  size_t n = strlen(id);
  if (in.src == MK_KRAKEN && n > 3) strlcpy(m.cur, id + n - 3, sizeof(m.cur));
  else strlcpy(m.cur, "EUR", sizeof(m.cur));
  m.valid = true;
  m.updated = now;
  m.err[0] = 0;
  mkVersion++;
}

// outside trading hours, poll exchanges only once an hour
static bool quiet(int i) {
  if (cfg.mk[i].src == MK_KRAKEN || !mk[i].valid) return false;
  time_t now = time(nullptr);
  struct tm lt;
  localtime_r(&now, &lt);
  bool closed = lt.tm_wday == 0 || lt.tm_wday == 6 || lt.tm_hour < 7 || lt.tm_hour >= 23;
  return closed && now - mk[i].updated < 3600;
}

void mkLoop() {
  if (!mkConfigured() || WiFi.status() != WL_CONNECTED || time(nullptr) < 1700000000) return;
  uint32_t ms = millis();
  if (!active) {
    if (!requested && (int32_t)(ms - nextRound) < 0) return;
    requested = false;
    active = true;
    cursor = 0;
  }
  if ((int32_t)(ms - nextStep) < 0) return;
  while (cursor < MK_MAX && !cfg.mk[cursor].src) cursor++;
  if (cursor >= MK_MAX) {
    active = false;
    nextRound = ms + cfg.mkPollSec * 1000UL;
    return;
  }
  int i = cursor++;
  if (!quiet(i)) fetch(i);
  nextStep = millis() + 250;  // the display keeps running between two fetches
}

// ------------------------------------------------------------------------------- search
static String urlEncode(const String &s) {
  String o;
  for (size_t i = 0; i < s.length(); i++) {
    uint8_t c = s[i];
    if (isalnum(c) || c == '-' || c == '_' || c == '.') o += (char)c;
    else {
      char b[4];
      snprintf(b, sizeof(b), "%%%02X", c);
      o += b;
    }
  }
  return o;
}

bool mkSearch(const String &q, void (*cb)(const char *, const char *, const char *, const char *, void *),
              void *ctx, String &errOut) {
  char err[64] = "";
  String path = "/_rpc/json/.lstc/instrument/search/main?q=" + urlEncode(q) + "&localeId=2";
  bool ok = httpsGet(LS_HOST, path, CA_CERTS, err, sizeof(err), [&](Stream &s) {
    if (!s.find((char *)"[")) return true;
    JsonDocument filter;
    filter["instrumentId"] = true;
    filter["displayname"] = true;
    filter["isin"] = true;
    filter["categorySymbol"] = true;
    for (int n = 0; n < 15; n++) {
      if (skipWs(s) == ']') break;
      JsonDocument e;
      if (deserializeJson(e, s, DeserializationOption::Filter(filter))) break;
      char id[16];
      snprintf(id, sizeof(id), "%lu", (unsigned long)(e["instrumentId"] | 0UL));
      cb(id, e["displayname"] | "", e["isin"] | "", e["categorySymbol"] | "", ctx);
      if (!s.findUntil((char *)",", (char *)"]")) break;
    }
    return true;
  });
  if (!ok) errOut = err;
  return ok;
}
