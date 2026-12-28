// Next 24 hours: a rain summary sentence, the temperature curve coloured by temperature, the
// chance of rain as bars, and the high and low with their time.
#include "screens/screens.h"
#include "sources/weather.h"
#include "ui/gfx.h"

using namespace ui;

static bool isWet(const WxHour &h) {
  return (h.pop != 255 && h.pop >= 50) || h.p10 >= 2 || (h.icon >= WX_RAIN && h.icon <= WX_THUNDER);
}

// "Rain", "Snow" … for the summary
static const char *precipWord(uint8_t icon) {
  return wxConditionText(icon == WX_SNOW || icon == WX_SLEET || icon == WX_HAIL || icon == WX_THUNDER ? icon : WX_RAIN);
}

static void summary(int n) {
  char b[96];
  int first = -1;
  for (int i = 0; i < n && first < 0; i++)
    if (isWet(wx.hours[i])) first = i;
  if (first < 0) {
    strlcpy(b, T(S_DRY_24H), sizeof(b));
  } else if (first == 0) {
    int end = -1;
    for (int i = 1; i < n && end < 0; i++)
      if (!isWet(wx.hours[i])) end = i;
    if (end > 0) snprintf(b, sizeof(b), T(S_WET_UNTIL), precipWord(wx.hours[0].icon), hourLabel(wx.hours[end].hour).c_str());
    else snprintf(b, sizeof(b), T(S_WET_CONTINUES), precipWord(wx.hours[0].icon));
  } else {
    snprintf(b, sizeof(b), T(S_WET_FROM), precipWord(wx.hours[first].icon), hourLabel(wx.hours[first].hour).c_str());
  }
  // long sentences (some languages) step down to the smaller font before they get shortened
  const uint8_t *f = width(b, F_T16) <= W - 2 * PAD ? F_T16 : F_T13;
  text(fit(b, W - 2 * PAD, f), PAD, 46 + XH / 8, LEFT, L1, BG, f);
}

void hourlyDraw(bool full) {
  if (!full) return;
  caption(T(S_NEXT_24H));
  int n = min<int>(25, wx.nHours);
  if (n < 2) return;
  summary(n);

  const int X0 = 16, X1 = 224, Y0 = 66 + XH / 8, Y1 = 142 + XH * 5 / 8, R0 = Y1 + 6, R1 = R0 + 18 + XH / 8;
  const int FOOT = 216 + XH - XH / 8;
  int16_t lo = INT16_MAX, hi = INT16_MIN;
  int imin = 0, imax = 0;
  for (int i = 0; i < n; i++) {
    int16_t t = wx.hours[i].t10;
    if (t < lo) lo = t, imin = i;
    if (t > hi) hi = t, imax = i;
  }
  float tlo = lo - 10, thi = hi + 10;
  if (thi - tlo < 40) {
    float m = (thi + tlo) / 2;
    tlo = m - 20;
    thi = m + 20;
  }
  float step = (X1 - X0) / (float)(n - 1);
  auto Y = [&](float t10) { return Y1 - (t10 - tlo) * (Y1 - Y0) / (thi - tlo); };

  // area: per column a vertical fade from the curve colour to black
  for (int x = X0; x <= X1; x++) {
    float fi = (x - X0) / step;
    int i = min<int>((int)fi, n - 2);
    float t = wx.hours[i].t10 + (wx.hours[i + 1].t10 - wx.hours[i].t10) * (fi - i);
    int y = (int)Y(t);
    uint16_t c = tempColor(t / 10.0f);
    for (int yy = y + 2; yy <= Y1; yy += 2) tft.drawFastVLine(x, yy, 2, mix(BG, c, 90 * (Y1 - yy) / max(1, Y1 - y)));
  }
  // base line and curve
  tft.drawFastHLine(X0, Y1 + 1, X1 - X0 + 1, SEP);
  for (int i = 0; i < n - 1; i++) {
    float t = (wx.hours[i].t10 + wx.hours[i + 1].t10) / 20.0f;
    tft.drawWideLine(X0 + i * step, Y(wx.hours[i].t10), X0 + (i + 1) * step, Y(wx.hours[i + 1].t10), 3,
                     tempColor(t), below(BG));
  }
  // high and low
  auto mark = [&](int i, bool top) {
    float x = X0 + i * step, y = Y(wx.hours[i].t10);
    tft.fillSmoothCircle(x, y, 5, BG, BG);
    tft.fillSmoothCircle(x, y, 3.5f, L1, BG);
    int tx = constrain((int)x, X0 + 12, X1 - 12);
    text(temp(wx.hours[i].t10), tx, top ? (int)y - 9 : (int)y + 20, CENTER, L1, BG, F_T13);
  };
  mark(imax, true);
  if (imin != imax) mark(imin, false);

  // chance of rain as bars
  for (int i = 0; i < n; i++) {
    const WxHour &h = wx.hours[i];
    uint8_t p = h.pop == 255 ? (h.p10 ? 60 : 0) : h.pop;
    if (p < 5) continue;
    int bh = max(2, (R1 - R0) * p / 100);
    int x = X0 + i * step - step / 2 + 1;
    tft.fillRect(max(X0, x), R1 - bh, max(2, (int)step - 2), bh, mix(BG, CYAN, 70 + p * 185 / 100));
  }
  tft.drawFastHLine(X0, R1 + 1, X1 - X0 + 1, SEP);

  // time axis
  for (int i = 0; i < n - 3; i += 6) {
    String l = i == 0 ? String(T(S_NOW)) : hourLabel(wx.hours[i].hour);
    int x = X0 + i * step;
    text(l, max(x, X0 + 14), R1 + 18, CENTER, L3, BG, F_T11);
  }
  // footer: high and low with their time
  char b[48];
  snprintf(b, sizeof(b), "↑ %s  %s", temp(hi).c_str(), hourLabel(wx.hours[imax].hour).c_str());
  text(b, PAD, FOOT, LEFT, L2, BG, F_T13);
  snprintf(b, sizeof(b), "↓ %s  %s", temp(lo).c_str(), hourLabel(wx.hours[imin].hour).c_str());
  text(b, W - PAD, FOOT, RIGHT, L2, BG, F_T13);
}
