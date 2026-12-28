#include "screens/chart.h"

#include "core/config.h"
#include "ui/gfx.h"

using namespace ui;

bool mkRange(const MkState &m, float &lo, float &hi, int &lastIdx) {
  lo = INFINITY;
  hi = -INFINITY;
  lastIdx = -1;
  if (!m.q) return false;
  for (int k = 0; k < MK_N; k++) {
    float v = mkAt(m, k);
    if (isnan(v)) continue;
    lo = min(lo, v);
    hi = max(hi, v);
    lastIdx = k;
  }
  if (m.ref > 0) {
    lo = min(lo, m.ref);
    hi = max(hi, m.ref);
  }
  if (lastIdx < 0) return false;
  float pad = max((hi - lo) * 0.08f, hi * 0.0005f);
  lo -= pad;
  hi += pad;
  return true;
}

void mkChart(const MkState &m, int X0, int Y0, int X1, int Y1, uint16_t col, uint16_t bg, bool area, float lw,
             bool dot, int step) {
  float lo, hi;
  int last;
  if (!mkRange(m, lo, hi, last)) return;
  auto X = [&](int k) { return X0 + k * (float)(X1 - X0) / (MK_N - 1); };
  auto Y = [&](float v) { return Y1 - (v - lo) * (Y1 - Y0) / (hi - lo); };
  int first = 0;
  while (first < last && isnan(mkAt(m, first))) first++;
  if (area) {
    for (int x = (int)X(first); x <= (int)X(last); x++) {
      float fk = (x - X0) * (MK_N - 1) / (float)(X1 - X0);
      int k = constrain((int)fk, first, max(first, last - 1));
      float f = constrain(fk - k, 0.0f, 1.0f);
      float a = mkAt(m, k), b = k + 1 <= last ? mkAt(m, k + 1) : a;
      int y = (int)Y(a + (b - a) * f);
      for (int yy = y + 2; yy <= Y1; yy += 2) tft.drawFastVLine(x, yy, 2, mix(bg, col, 70 * (Y1 - yy) / max(1, Y1 - y)));
    }
  }
  if (m.ref > 0) {  // reference line, dotted
    int y = (int)Y(m.ref);
    for (int x = X0; x <= X1; x += 4) tft.drawPixel(x, y, L3);
  }
  float px = -1, py = 0;
  for (int k = first; k <= last; k = (k < last && k + step > last) ? last : k + step) {
    float sum = 0;
    int cnt = 0;
    for (int j = k; j < min(k + step, last + 1); j++)
      if (!isnan(mkAt(m, j))) sum += mkAt(m, j), cnt++;
    if (!cnt) continue;
    float x = X(k), y = Y(k == last ? mkAt(m, last) : sum / cnt);
    if (px >= 0) tft.drawWideLine(px, py, x, y, lw, col, below(bg));
    px = x;
    py = y;
  }
  if (dot && px >= 0) {
    tft.fillSmoothCircle(px, py, 5.5f, bg, bg);
    tft.fillSmoothCircle(px, py, 3.5f, col, bg);
  }
}

void mkAxis(const MkState &m, int x0, int x1, int y, uint16_t col) {
  if (m.t1 <= m.t0) return;
  long span = m.t1 - m.t0;
  int every = span > 15 * 3600L ? 6 : 4;
  long off = tzOffsetMin() * 60L;
  time_t lt0 = m.t0 + off;
  for (time_t t = ((lt0 + 3599) / 3600) * 3600; t <= m.t1 + off; t += 3600) {
    int h = (t / 3600) % 24;
    if (h % every) continue;
    int x = x0 + (long)(t - lt0) * (x1 - x0) / span;
    if (x < x0 + 10 || x > x1 - 10) continue;
    text(hourLabel(h), x, y, CENTER, col, BG, F_T11);
  }
}

String mkPrice(int i, bool withCurrency) {
  char b[24];
  mkFormat(mk[i].last, b, sizeof(b));
  String s = b;
  if (withCurrency) s += String(" ") + mkCurrencySign(mk[i].cur);
  return s;
}
