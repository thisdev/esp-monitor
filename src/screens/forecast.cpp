// Forecast: up to 5 days, each with icon, chance of rain, low and high on a shared temperature
// scale (like the 10-day list in iOS Weather).
#include "screens/screens.h"
#include "sources/weather.h"
#include "ui/gfx.h"

using namespace ui;

void forecastDraw(bool full) {
  if (!full) return;
  caption(T(S_FORECAST));
  text(fit(locationName().c_str(), 120, F_T11), W - PAD, CAPTION_Y, RIGHT, L3, BG, F_T11);
  int n = min<int>(5, wx.nDays);
  if (n < 1) return;
  int16_t lo = INT16_MAX, hi = INT16_MIN;
  for (int i = 0; i < n; i++) {
    lo = min(lo, wx.days[i].tmin10);
    hi = max(hi, wx.days[i].tmax10);
  }
  if (hi - lo < 20) hi = lo + 20;
  const int TOP = 34 + XH / 8, RH = min(40 + XH / 8, (SAFE_B - TOP) / n), BX0 = 132, BX1 = 186;
  for (int i = 0; i < n; i++) {
    const WxDay &d = wx.days[i];
    int y = TOP + i * RH, cy = y + RH / 2, base = cy + 6;
    text(i == 0 ? T(S_TODAY) : T(S_SUN + d.wday), PAD, base, LEFT, L1, BG, F_T16);
    bool pop = d.pop != 255 && d.pop >= 30;
    drawIcon(d.icon, 74, pop ? cy - 6 : cy, pop ? 24 : 28);
    if (pop) {
      char b[8];
      snprintf(b, sizeof(b), "%d %%", d.pop);
      text(b, 74, cy + 16, CENTER, CYAN, BG, F_T11);
    }
    text(temp(d.tmin10), BX0 - 7, base, RIGHT, L2, BG, F_T16);
    text(temp(d.tmax10), W - PAD, base, RIGHT, L1, BG, F_T16);
    // bar: the whole range in grey, the day's range in colour
    tft.fillSmoothRoundRect(BX0, cy - 2, BX1 - BX0, 5, 2, CARD2, BG);
    int a = BX0 + (long)(d.tmin10 - lo) * (BX1 - BX0) / (hi - lo);
    int b = BX0 + (long)(d.tmax10 - lo) * (BX1 - BX0) / (hi - lo);
    tempBar(a, b, cy - 2, 5, d.tmin10 / 10.0f, d.tmax10 / 10.0f, CARD2);
    if (i == 0 && wx.cur.valid) {  // current temperature as a dot
      int x = BX0 + (long)constrain(wx.cur.t10 - lo, 0, hi - lo) * (BX1 - BX0) / (hi - lo);
      tft.fillSmoothCircle(x, cy, 4, BG, CARD2);
      tft.fillSmoothCircle(x, cy, 2.6f, L1, BG);
    }
    if (i < n - 1) tft.drawFastHLine(PAD, y + RH - 1, W - 2 * PAD, c565(36, 36, 38));
  }
}
