// Home screen in the style of the iOS weather widget: a sky gradient that follows the time of day
// and the weather, the date and place on top, the temperature large, the time beside it, and at
// the bottom the condition, high and low, sunrise and sunset.
//
// Rendering: the display cannot be read back, so the screen is composed off-screen in 16-pixel
// strips (7.5 KB) and then pushed. In a strip, readPixel() works: text and shapes blend their
// anti-aliased edges with the real gradient below. The gradient is ordered-dithered (Bayer 4×4),
// so RGB565 shows no banding.
#include "core/config.h"
#include "screens/screens.h"
#include "sources/ha.h"
#include "sources/sun.h"
#include "sources/weather.h"
#include "ui/gfx.h"

using namespace ui;

// Preview for screenshots: another time of day / weather icon
static int simMinute = -1, simIcon = -1;
static uint32_t renderMs = 0;
static uint32_t haDrawn = 0;

void homeSimulate(int minute, int icon) {
  simMinute = minute;
  simIcon = icon;
}
uint32_t homeRenderMs() { return renderMs; }

// Layout (baselines)
static const int XL = 16, XR = 224;    // text column
static const int Y_DATE = 29 + XH / 8;          // date
static const int Y_PLACE = 54 + XH / 6;         // place name
static const int Y_TEMP = 128 + XH * 2 / 5;         // temperature and time
static const int Y_ICON = 154 + XH - XH / 8;         // centre of the weather icon
static const int Y_COND = 190 + XH - XH / 8;         // condition / sunrise
static const int Y_HILO = 213 + XH - XH / 8;         // high and low / sunset

// ------------------------------------------------------------------ strip buffer
// The buffer is accessed in pixels, everything else is in layout units. On a board with a frame
// buffer the one strip is the whole picture.
static uint16_t *SB = nullptr;
static int SY0 = 0, SH = 0;

static inline uint16_t sw(uint16_t c) { return (c >> 8) | (c << 8); }
static inline bool inStrip(int y) { return y >= SY0 && y < SY0 + SH; }
static inline bool band(int ya, int yb) { return px(yb) >= SY0 && px(ya) < SY0 + SH; }
static inline void blend(int x, int y, uint16_t c, int a) {
  if (a <= 0 || (unsigned)x >= SCREEN_W || !inStrip(y)) return;
  uint16_t &p = SB[(y - SY0) * SCREEN_W + x];
  p = sw(a >= 255 ? c : lcd.alphaBlend(a, c, sw(p)));
}

static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static float smooth(float e0, float e1, float x) {
  float t = clamp01((x - e0) / (e1 - e0));
  return t * t * (3 - 2 * t);
}

// ------------------------------------------------------------------ sky
struct Rgb {
  float r, g, b;
};
static Rgb lerpc(const Rgb &a, const Rgb &b, float t) {
  return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}
static Rgb scaleTo(const Rgb &c, float maxLum) {  // keep white text readable
  float l = 0.3f * c.r + 0.59f * c.g + 0.11f * c.b;
  if (l <= maxLum) return c;
  float k = maxLum / l;
  return {c.r * k, c.g * k, c.b * k};
}

static Rgb skyTop, skyBottom;
static float sunP = 0;   // sun height: 1 = noon, 0 = horizon, −1 = deep night
static float starK = 0;  // visibility of the stars
static int riseM = 390, setM = 1050, nowM = 0;
static bool hasSun = false;  // real sunrise/sunset known
static uint8_t skyIcon = WX_UNKNOWN;

static float solarH(float m) {
  float noon = (riseM + setM) / 2.0f;
  float c0 = cosf(PI * (setM - riseM) / 1440.0f);
  return (cosf(2 * PI * (m - noon) / 1440.0f) - c0) / (1 - c0);
}

static void computeSky() {
  nowM = simMinute >= 0 ? simMinute : now.tm_hour * 60 + now.tm_min;
  float m = nowM + (simMinute >= 0 ? 0 : now.tm_sec / 60.0f);
  hasSun = false;
  riseM = 390;
  setM = 1050;
  if (cfg.hasLoc && timeValid) {
    int r, s;
    sunTimes(cfg.lat, cfg.lon, now.tm_yday + 1, tzOffsetMin(), r, s);
    if (r >= 0 && s > r) {
      riseM = r;
      setM = s;
      hasSun = true;
    }
  }
  if (m >= riseM && m < setM) {
    sunP = solarH(m);
  } else {  // night: distance to the nearest sunrise or sunset
    float d = m >= setM ? min(m - setM, riseM + 1440 - m) : min(riseM - m, m + 1440 - setM);
    sunP = -min(1.0f, d / 90.0f);
  }

  // Colour keys: sun height → top and bottom of the gradient
  static const struct {
    float p;
    Rgb top, bottom;
  } K[] = {
      {-1.00f, {8, 12, 34}, {30, 40, 78}},       // night
      {-0.55f, {12, 18, 48}, {44, 54, 104}},     // late dusk
      {-0.22f, {26, 34, 84}, {104, 82, 132}},    // blue hour, violet below
      {0.00f, {44, 62, 122}, {214, 132, 100}},   // sunrise / sunset
      {0.12f, {50, 96, 172}, {206, 160, 132}},   // golden hour
      {0.40f, {32, 98, 190}, {104, 160, 226}},   // day
      {1.00f, {26, 92, 196}, {98, 158, 230}},    // noon
  };
  const int N = sizeof(K) / sizeof(K[0]);
  int i = 1;
  while (i < N - 1 && sunP > K[i].p) i++;
  float t = clamp01((sunP - K[i - 1].p) / (K[i].p - K[i - 1].p));
  skyTop = lerpc(K[i - 1].top, K[i].top, t);
  skyBottom = lerpc(K[i - 1].bottom, K[i].bottom, t);

  // Weather: clouds desaturate and darken the sky
  skyIcon = simIcon >= 0 ? simIcon : (wx.cur.valid ? wx.cur.icon : WX_UNKNOWN);
  float desat = 0, dark = 1, tintK = 0;
  Rgb tint = {0, 0, 0};
  switch (skyIcon) {
    case WX_PARTLY_DAY:
    case WX_PARTLY_NIGHT: desat = 0.2f; break;
    case WX_CLOUDY: desat = 0.55f; dark = 0.86f; break;
    case WX_FOG: desat = 0.7f; dark = 0.9f; tint = {150, 150, 155}; tintK = 0.2f; break;
    case WX_RAIN:
    case WX_SLEET:
    case WX_HAIL: desat = 0.6f; dark = 0.72f; tint = {40, 60, 90}; tintK = 0.2f; break;
    case WX_SNOW: desat = 0.7f; dark = 0.88f; tint = {180, 190, 205}; tintK = 0.15f; break;
    case WX_THUNDER: desat = 0.7f; dark = 0.55f; tint = {60, 40, 90}; tintK = 0.25f; break;
  }
  float lightK = max(0.15f, (sunP + 1) / 2);
  auto adjust = [&](Rgb &c) {
    float l = 0.3f * c.r + 0.59f * c.g + 0.11f * c.b;
    c = lerpc(c, {l, l, l}, desat);
    c = {c.r * dark, c.g * dark, c.b * dark};
    if (tintK > 0) c = lerpc(c, {tint.r * lightK, tint.g * lightK, tint.b * lightK}, tintK);
  };
  adjust(skyTop);
  adjust(skyBottom);
  skyTop = scaleTo(skyTop, 105);
  skyBottom = scaleTo(skyBottom, 150);

  bool clearSky = skyIcon == WX_CLEAR_NIGHT || skyIcon == WX_CLEAR_DAY || skyIcon == WX_WIND ||
                  skyIcon == WX_UNKNOWN || skyIcon == WX_PARTLY_NIGHT || skyIcon == WX_PARTLY_DAY;
  starK = clearSky ? 0.6f * smooth(0.2f, 0.75f, -sunP) : 0;
  if (skyIcon == WX_PARTLY_NIGHT || skyIcon == WX_PARTLY_DAY) starK *= 0.5f;
}

static Rgb skyRgb(float y) { return lerpc(skyTop, skyBottom, clamp01(y / (H - 1.0f))); }
static uint16_t skyAt(int y) {
  Rgb c = skyRgb(y);
  return c565(c.r, c.g, c.b);
}
// White (or another colour) at alpha a over the sky at height y
static uint16_t onSky(int y, uint8_t a, uint16_t c = TFT_WHITE) { return mix(skyAt(y), c, a); }

static void skyFill() {
  static const uint8_t BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  for (int r = 0; r < SH; r++) {
    int y = SY0 + r;
    Rgb c = skyRgb(y / UNIT);
    uint16_t pat[4];
    for (int i = 0; i < 4; i++) {
      float t = (BAYER[y & 3][i] + 0.5f) / 16.0f;
      int R = min(31, (int)(c.r * 31 / 255 + t)), G = min(63, (int)(c.g * 63 / 255 + t)),
          B = min(31, (int)(c.b * 31 / 255 + t));
      pat[i] = sw((R << 11) | (G << 5) | B);
    }
    uint16_t *row = SB + r * SCREEN_W;
    for (int x = 0; x < SCREEN_W; x++) row[x] = pat[x & 3];
  }
}

// Fixed pseudo-random sequence: the stars stay in place
static uint32_t rnd(uint32_t &s) {
  s = s * 1103515245u + 12345u;
  return (s >> 8) & 0xFFFF;
}

static void stars() {
  if (starK <= 0.01f || !band(0, 150)) return;
  uint32_t s = 20261210;
  for (int i = 0; i < 40; i++) {
    int x = rnd(s) % 240, y = rnd(s) % 150;
    int br = rnd(s) % 100;
    float tw = 0.75f + 0.25f * (((i * 7 + nowM) % 5) / 4.0f);  // twinkle from minute to minute
    int a = starK * (0.2f + 0.6f * br / 100.0f) * tw * 255;
    blend(px(x), px(y), TFT_WHITE, a);
    if (UNIT > 1 && br > 50) blend(px(x) + 1, px(y), TFT_WHITE, a);  // finer pixels: some stars get two
  }
}

// ------------------------------------------------------------------ small symbols
// Anti-aliased filled polygon (convex), 4×4 supersampling
static void fillPoly(const float *ux, const float *uy, int n, uint16_t c, uint8_t alpha = 255) {
  float px[4], py[4], x0 = SCREEN_W, x1 = 0, y0 = SCREEN_H, y1 = 0;  // in pixels
  for (int i = 0; i < n; i++) {
    px[i] = ux[i] * UNIT, py[i] = uy[i] * UNIT;
    x0 = min(x0, px[i]), x1 = max(x1, px[i]), y0 = min(y0, py[i]), y1 = max(y1, py[i]);
  }
  for (int y = max((int)y0, SY0); y <= min((int)y1, SY0 + SH - 1); y++)
    for (int x = (int)x0; x <= (int)x1; x++) {
      int hits = 0;
      for (int sy = 0; sy < 4; sy++)
        for (int sx = 0; sx < 4; sx++) {
          float qx = x + (sx + 0.5f) / 4, qy = y + (sy + 0.5f) / 4;
          bool in = true;
          for (int i = 0; i < n && in; i++) {
            int j = (i + 1) % n;
            in = (px[j] - px[i]) * (qy - py[i]) - (py[j] - py[i]) * (qx - px[i]) >= 0;
          }
          hits += in;
        }
      if (hits) blend(x, y, c, alpha * hits / 16);
    }
}

// The location arrow (as in iOS), pointing up and to the right; (x, y) = centre
static void locationArrow(float x, float y, float s, uint16_t c) {
  // arrow pointing up, as two convex halves, rotated by 45°
  const float U[2][3][2] = {{{0, -1}, {0, 0.45f}, {-0.75f, 0.85f}}, {{0, -1}, {0.75f, 0.85f}, {0, 0.45f}}};
  const float co = 0.7071f, si = 0.7071f;
  for (auto &tri : U) {
    float px[3], py[3];
    for (int k = 0; k < 3; k++) {
      px[k] = x + (tri[k][0] * co - tri[k][1] * si) * s;
      py[k] = y + (tri[k][0] * si + tri[k][1] * co) * s;
    }
    // keep the winding the same for the inside test
    float cross = (px[1] - px[0]) * (py[2] - py[0]) - (py[1] - py[0]) * (px[2] - px[0]);
    if (cross < 0) {
      std::swap(px[1], px[2]);
      std::swap(py[1], py[2]);
    }
    fillPoly(px, py, 3, c);
  }
}

// Sunrise / sunset: a half sun with rays on a horizon line, a small triangle below shows the
// direction. (cx, hy) = centre of the horizon line.
static void sunEvent(float cx, float hy, bool rise, uint16_t c) {
  if (!band((int)hy - 10, (int)hy + 9)) return;
  const float r = 3.6f;
  const float pr = r * UNIT, px0 = cx * UNIT, py0 = hy * UNIT;  // in pixels
  for (int y = (int)(py0 - pr - 1); y <= (int)py0; y++)  // half disc
    for (int x = (int)(px0 - pr - 1); x <= (int)(px0 + pr + 1); x++) {
      float dx = x + 0.5f - px0, dy = y + 0.5f - py0, d = sqrtf(dx * dx + dy * dy);
      float cov = clamp01(pr - d + 0.5f) * clamp01(py0 - (y + 0.5f) + 0.5f);
      if (cov > 0) blend(x, y, c, (int)(cov * 255));
    }
  for (int k = 0; k < 5; k++) {  // rays at 0°, 45°, 90°, 135°, 180°
    float a = PI * k / 4, ca = cosf(a), sa = sinf(a);
    tft.drawWideLine(cx + ca * (r + 1.8f), hy - 1 - sa * (r + 1.8f), cx + ca * (r + 3.8f), hy - 1 - sa * (r + 3.8f), 1.3f,
                     c, READ_BACK);
  }
  tft.drawWideLine(cx - 7, hy + 1, cx + 7, hy + 1, 1.4f, c, READ_BACK);  // horizon
  float ty = hy + 4.2f;  // direction: up for sunrise, down for sunset
  float px[3] = {cx - 4.0f, cx + 4.0f, cx}, py[3];
  if (rise) {
    py[0] = py[1] = ty + 3.8f;
    py[2] = ty;
  } else {
    py[0] = py[1] = ty;
    py[2] = ty + 3.8f;
  }
  float cross = (px[1] - px[0]) * (py[2] - py[0]) - (py[1] - py[0]) * (px[2] - px[0]);
  if (cross < 0) {
    std::swap(px[1], px[2]);
    std::swap(py[1], py[2]);
  }
  fillPoly(px, py, 3, c);
}

// Crescent moon, blended over the sky (the generic icon would cut it out with black)
static void crescent(float cx, float cy, float r) {
  cx *= UNIT, cy *= UNIT, r *= UNIT;  // pixels from here on
  float ox = cx + r * 0.5f, oy = cy - r * 0.4f, orr = r * 0.85f;
  for (int y = (int)(cy - r - 1); y <= (int)(cy + r + 1); y++) {
    if (!inStrip(y)) continue;
    for (int x = (int)(cx - r - 1); x <= (int)(cx + r + 1); x++) {
      float px = x + 0.5f, py = y + 0.5f;
      float d1 = sqrtf((px - cx) * (px - cx) + (py - cy) * (py - cy));
      float d2 = sqrtf((px - ox) * (px - ox) + (py - oy) * (py - oy));
      float cov = clamp01(r - d1 + 0.5f) * clamp01(d2 - orr + 0.5f);
      if (cov > 0) blend(x, y, MOON, (int)(cov * 255));
    }
  }
}

// ------------------------------------------------------------------ content
// The text colour as background colour as well: the edges blend with the sky below
static int label(const String &s, int x, int y, Align al, uint16_t c, const uint8_t *f) {
  return text(s, x, y, al, c, c, f);
}

static bool timeBeside = true;  // time next to the temperature (else in the date row)

static String tempText() {
  if (simIcon >= 0) return temp(90);
  return wx.cur.valid ? temp(wx.cur.t10) : String("–");
}

static void header() {
  // decide where the time goes: beside the temperature if both fit, else top right
  String tt = timeValid ? hhmm(nowM) : String("");
  int wt = width(tempText().c_str(), F_TEMP);
  int timeW = tt.length() ? width(tt.c_str(), F_TIME) : 0;
  timeBeside = wt + 14 + timeW <= XR - XL;

  if (band(Y_DATE - 14, Y_DATE + 4)) {
    int right = XR;
    if (!timeBeside && tt.length()) right -= label(tt, XR, Y_DATE, RIGHT, TFT_WHITE, F_T16) + 10;
    String date = timeValid ? fit(dateText(now, true).c_str(), right - XL, F_T13) : String();
    if (timeValid) label(date, XL, Y_DATE, LEFT, onSky(Y_DATE, 215), F_T13);
  }
  if (band(Y_PLACE - 18, Y_PLACE + 5)) {
    String place = fit(locationName().c_str(), XR - XL - 20, F_T20);
    int w = label(place, XL, Y_PLACE, LEFT, TFT_WHITE, F_T20);
    if (cfg.hasLoc) locationArrow(XL + w + 10, Y_PLACE - 7, 5.2f, TFT_WHITE);
  }
  if (band(Y_TEMP - 58, Y_TEMP + 2)) {
    label(tempText(), XL - 3, Y_TEMP, LEFT, TFT_WHITE, F_TEMP);
    if (timeBeside && tt.length()) label(tt, XR, Y_TEMP, RIGHT, TFT_WHITE, F_TIME);
  }
}

// Line 2: Home Assistant values instead of high and low, if enabled
static bool haLine(int avail, uint16_t col) {
  if (!cfg.haOnHome) return false;
  String hv;
  int n = 0;
  for (int i = 0; i < HA_TILES && n < 2; i++)
    if (cfg.haTiles[i].entity[0] && ha.v[i].valid) {
      char val[32], unit[16];
      haFormat(ha.v[i], val, sizeof(val), unit, sizeof(unit));
      String one = String(haLabel(i)) + " " + val + (unit[0] ? " " : "") + unit;
      if (n && width((hv + " · " + one).c_str(), F_T16) > avail) break;
      hv += (n ? " · " : "") + one;
      n++;
    }
  if (!n) return false;
  label(fit(hv.c_str(), avail, F_T16), XL, Y_HILO, LEFT, col, F_T16);
  return true;
}

static void footer() {
  if (!band(Y_ICON - 16, Y_HILO + 5)) return;
  // right column: sunrise and sunset
  int colL = XR;
  if (hasSun) {
    uint16_t c = onSky(Y_COND, 225);
    int w1 = width(hhmm(riseM).c_str(), F_T16), w2 = width(hhmm(setM).c_str(), F_T16);
    int w = max(w1, w2);
    label(hhmm(riseM), XR, Y_COND, RIGHT, c, F_T16);
    label(hhmm(setM), XR, Y_HILO, RIGHT, c, F_T16);
    sunEvent(XR - w - 13, Y_COND - 7, true, c);
    sunEvent(XR - w - 13, Y_HILO - 7, false, c);
    colL = XR - w - 28;
  }
  int avail = colL - XL;

  if (!wx.cur.valid && simIcon < 0) {
    const char *m = !cfg.hasLoc ? T(S_SET_LOCATION) : wx.lastError[0] ? wx.lastError : T(S_WX_LOADING);
    uint16_t c = onSky(Y_COND, 215);
    wrap(m, XL + avail / 2, Y_COND, avail, 22, 2, c, c, F_T16);
    return;
  }
  // icon
  iconBg = READ_BACK;
  moonHook = crescent;
  drawIcon(skyIcon, XL + 13, Y_ICON, 30);
  moonHook = nullptr;
  iconBg = BG;

  // line 1: condition, or a warning as a coloured pill
  bool alert = wx.nAlerts > 0 && simIcon < 0;
  if (alert) {
    uint16_t tc, bg = alertColor(wx.alerts[0].severity, tc);
    String ev = fit(wx.alerts[0].event, avail - 16, F_T13);
    int w = width(ev.c_str(), F_T13) + 16;
    tft.fillSmoothRoundRect(XL - 2, Y_COND - 15, w, 21, 10, bg, READ_BACK);
    text(ev, XL - 2 + w / 2, Y_COND, CENTER, tc, bg, F_T13);
  } else {
    label(fit(wxConditionText(skyIcon), avail, F_T16), XL, Y_COND, LEFT, TFT_WHITE, F_T16);
  }
  // line 2: Home Assistant, or today's high and low
  uint16_t c2 = onSky(Y_HILO, 235);
  if (haLine(avail, c2) || (!wx.valid && simIcon < 0)) return;
  const WxDay &d = wx.days[0];
  char hl[40];
  snprintf(hl, sizeof(hl), T(S_HIGH_LOW), temp(d.tmax10).c_str(), temp(d.tmin10).c_str());
  label(fit(hl, avail, F_T16), XL, Y_HILO, LEFT, c2, F_T16);
}

// ------------------------------------------------------------------ composition
static void renderStrip(StripCanvas &c) {
  SB = c.pixels();
  SY0 = c.top();
  SH = c.rows();
  computeSky();
  skyFill();
  stars();
  header();
  footer();
}

// Render the rows ya..yb and push them to the display
static void compose(int ya, int yb) {
  uint32_t t0 = millis();
#if FRAME_BUFFER
  renderStrip(lcd);  // everything: fast enough here
  renderMs = millis() - t0;
#else
  StripCanvas sc(&lcd);
  if (!sc.begin(16)) return;
  for (int y = (ya / 16) * 16; y < yb && y < 240; y += 16) {
    gfx = &sc;
    sc.setStrip(y);
    renderStrip(sc);
    gfx = &lcd;
    lcd.pushImage(0, y, 240, sc.rows(), sc.pixels());
    yield();
  }
  gfx = &lcd;
  if (sc.fontLoaded) sc.unloadFont();
  sc.deleteSprite();
  if (ya == 0 && yb >= 240) renderMs = millis() - t0;
#endif
}

void homeDraw(bool full) {
  if (capturing()) {  // screenshot: render exactly this strip into the screenshot canvas
    renderStrip(*cap);
    return;
  }
  if (full || newMinute()) {
    haDrawn = ha.version;
    compose(0, H);
  } else if (cfg.haOnHome && ha.version != haDrawn) {
    haDrawn = ha.version;
    compose(Y_HILO - 16, Y_HILO + 6);
  }
}
