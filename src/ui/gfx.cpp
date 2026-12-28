#include "ui/gfx.h"

#include "core/config.h"
#include "sources/weather.h"

namespace ui {

Display lcd;
Canvas *gfx = &lcd;
StripCanvas *cap = nullptr;

// ------------------------------------------------------------------ colours
uint16_t CARD, CARD2, SEP, L1, L2, L3, BLUE, CYAN, GREEN, RED, ORANGE, YELLOW, INDIGO, ACC, MOON, CLOUD,
    CLOUD_DARK, RAIN;

uint16_t c565(uint8_t r, uint8_t g, uint8_t b) { return lcd.color565(r, g, b); }
uint16_t rgb(uint32_t c) { return c565((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF); }
uint16_t mix(uint16_t a, uint16_t b, uint8_t t) { return lcd.alphaBlend(t, b, a); }

void initColors() {
  // Apple dark-mode system colours
  CARD = c565(28, 28, 30);
  CARD2 = c565(44, 44, 46);
  SEP = c565(48, 48, 52);
  L1 = TFT_WHITE;
  L2 = c565(152, 152, 159);
  L3 = c565(88, 88, 94);
  BLUE = c565(10, 132, 255);
  CYAN = c565(100, 210, 255);
  GREEN = c565(48, 209, 88);
  RED = c565(255, 69, 58);
  ORANGE = c565(255, 159, 10);
  YELLOW = c565(255, 214, 10);
  INDIGO = c565(94, 92, 230);
  ACC = rgb(cfg.accent);
  MOON = c565(255, 236, 170);
  CLOUD = c565(235, 235, 240);
  CLOUD_DARK = c565(142, 142, 147);
  RAIN = c565(64, 200, 255);
}

uint16_t tempColor(float t) {
  static const struct {
    float t;
    uint8_t r, g, b;
  } S[] = {{-10, 94, 92, 230}, {0, 10, 132, 255}, {8, 100, 210, 255}, {14, 48, 209, 88},
           {20, 255, 214, 10}, {26, 255, 159, 10}, {32, 255, 69, 58}};
  const int N = sizeof(S) / sizeof(S[0]);
  if (t <= S[0].t) return c565(S[0].r, S[0].g, S[0].b);
  for (int i = 1; i < N; i++)
    if (t <= S[i].t) {
      float f = (t - S[i - 1].t) / (S[i].t - S[i - 1].t);
      return c565(S[i - 1].r + (S[i].r - S[i - 1].r) * f, S[i - 1].g + (S[i].g - S[i - 1].g) * f,
                  S[i - 1].b + (S[i].b - S[i - 1].b) * f);
    }
  return c565(S[N - 1].r, S[N - 1].g, S[N - 1].b);
}

uint16_t trendColor(float c) { return isnan(c) ? L2 : c >= 0 ? GREEN : RED; }

uint16_t alertColor(uint8_t sev, uint16_t &textCol) {
  switch (sev) {
    case 4: textCol = TFT_WHITE; return c565(150, 0, 170);
    case 3: textCol = TFT_WHITE; return c565(215, 30, 30);
    case 2: textCol = TFT_BLACK; return c565(255, 135, 0);
    default: textCol = TFT_BLACK; return c565(255, 210, 0);
  }
}

// ------------------------------------------------------------------ text
// The fonts have the size of the picture's pixels, so text works in pixels
void useFont(const uint8_t *f) {
  TFT_eSPI &d = pixelTarget(tft);
  if (!d.fontLoaded || d.gFont.gArray != f) d.loadFont(f);
}

void releaseFont() {
  TFT_eSPI &d = pixelTarget(tft);
  if (d.fontLoaded) d.unloadFont();
}

static int units(int pixels) { return SCREEN_W == 240 ? pixels : (int)lroundf(pixels / UNIT); }

// TFT_eSPI draws normal spaces too narrow in smooth fonts; no-break spaces have the real width.
static const char *nb(const char *s, char *buf, size_t len) {
  size_t o = 0;
  for (; *s && o + 3 < len; s++) {
    if (*s == ' ') {
      buf[o++] = (char)0xC2;
      buf[o++] = (char)0xA0;
    } else {
      buf[o++] = *s;
    }
  }
  buf[o] = 0;
  return buf;
}

int width(const char *s, const uint8_t *f) {
  char b[160];
  useFont(f);
  return units(pixelTarget(tft).textWidth(nb(s, b, sizeof(b))));
}

int text(const char *s, int x, int y, Align al, uint16_t fg, uint16_t bg, const uint8_t *f, bool fill) {
  char b[160];
  nb(s, b, sizeof(b));
  useFont(f);
  TFT_eSPI &d = pixelTarget(tft);
  int w = d.textWidth(b);
  int x0 = al == LEFT ? px(x) : al == CENTER ? px(x) - w / 2 : px(x) - w;
  d.setTextColor(fg, bg, fill);
  d.setTextWrap(false, false);
  d.setCursor(x0, px(y) - d.gFont.maxAscent);
  d.print(b);
  return units(w);
}

int text(const String &s, int x, int y, Align al, uint16_t fg, uint16_t bg, const uint8_t *f, bool fill) {
  return text(s.c_str(), x, y, al, fg, bg, f, fill);
}

String fit(const char *s, int maxW, const uint8_t *f) {
  String t = s;
  if (width(t.c_str(), f) <= maxW) return t;
  while (t.length()) {
    size_t n = t.length() - 1;
    while (n && ((uint8_t)t[n] & 0xC0) == 0x80) n--;  // never cut a UTF-8 sequence
    t.remove(n);
    t.trim();
    if (width((t + "…").c_str(), f) <= maxW) return t + "…";
  }
  return t;
}

int wrap(const char *s, int cx, int y, int maxW, int lineH, int maxLines, uint16_t fg, uint16_t bg,
         const uint8_t *f, bool measureOnly) {
  String src = String(s) + ' ', line, word;
  int lines = 0;
  auto flush = [&]() {
    if (!line.length() || lines >= maxLines) return;
    if (!measureOnly) {
      String out = line;
      if (lines == maxLines - 1 && width(out.c_str(), f) > maxW) out = fit(out.c_str(), maxW, f);
      text(out, cx, y + lines * lineH, CENTER, fg, bg, f);
    }
    lines++;
    line = "";
  };
  for (size_t i = 0; i < src.length(); i++) {
    char c = src[i];
    if (c == ' ' || c == '\n') {
      String cand = line.length() ? line + ' ' + word : word;
      if (width(cand.c_str(), f) > maxW && line.length()) {
        flush();
        line = word;
      } else {
        line = cand;
      }
      word = "";
      if (c == '\n') flush();
    } else {
      word += c;
    }
  }
  flush();
  return lines;
}

void title(const char *s) { text(s, PAD, TITLE_Y, LEFT, L1, BG, F_T20); }
void caption(const char *s, int y) { text(s, PAD, y, LEFT, L2, BG, F_T11); }
void card(int x, int y, int w, int h, int r, uint16_t col, uint16_t under) {
  tft.fillSmoothRoundRect(x, y, w, h, r, col, under);
}

// ------------------------------------------------------------------ formatting
String temp(int16_t t10) {
  int v = t10 >= 0 ? (t10 + 5) / 10 : -((-t10 + 5) / 10);
  char b[12];
  snprintf(b, sizeof(b), "%s%d°", v < 0 ? "−" : "", abs(v));
  return b;
}

String hhmm(int m) {
  char b[8];
  m = ((m % 1440) + 1440) % 1440;
  snprintf(b, sizeof(b), "%02d:%02d", m / 60, m % 60);
  return b;
}

String hourLabel(int h) {
  char b[16];
  snprintf(b, sizeof(b), T(S_HOUR), h);
  return b;
}

String dateText(const struct tm &t, bool longForm) {
  String out;
  const char *p = T(longForm ? S_DATE_LONG : S_DATE_SHORT);
  char pat[48];
  strlcpy(pat, p, sizeof(pat));  // T() buffers are reused below
  for (const char *s = pat; *s; s++) {
    if (s[0] == '{' && s[1] && s[2] == '}') {
      switch (s[1]) {
        case 'W': out += T(S_SUNDAY + t.tm_wday); break;
        case 'w': out += T(S_SUN + t.tm_wday); break;
        case 'D': out += t.tm_mday; break;
        case 'M': out += T(S_JANUARY + t.tm_mon); break;
        case 'm': out += t.tm_mon + 1; break;
      }
      s += 2;
    } else {
      out += *s;
    }
  }
  return out;
}

String decimal(float v, int dec) {
  char b[24];
  snprintf(b, sizeof(b), "%.*f", dec, v);
  String s = b;
  s.replace(".", T(S_DECIMAL));
  return s;
}

String percent(float c) {
  if (isnan(c)) return "–";
  return String(c >= 0 ? "+" : "−") + decimal(fabsf(c), 2) + " %";
}

// ------------------------------------------------------------------ time
struct tm now;
bool timeValid = false;
int prevSec = -1, prevMin = -1, prevDay = -1;

void readTime() {
  time_t t = time(nullptr);
  timeValid = t > 1700000000;
  localtime_r(&t, &now);
}

int tzOffsetMin() {
  time_t t = time(nullptr);
  struct tm g, l;
  gmtime_r(&t, &g);
  localtime_r(&t, &l);
  int off = (l.tm_hour - g.tm_hour) * 60 + (l.tm_min - g.tm_min);
  if (l.tm_yday != g.tm_yday) off += (l.tm_year > g.tm_year || l.tm_yday > g.tm_yday) ? 1440 : -1440;
  return off;
}

const char *placeOverride = nullptr;

String locationName() {
  if (placeOverride) return placeOverride;
  if (cfg.locName[0]) return cfg.locName;
  if (wx.stationName[0]) return wx.stationName;
  return T(S_WEATHER);
}

}  // namespace ui
