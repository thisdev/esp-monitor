// Single quote: price large, change as a pill, a 24-hour chart with time axis, high and low.
// With several quotes and no fixed choice, each appearance shows the next one.
#include "core/config.h"
#include "screens/chart.h"
#include "screens/screens.h"
#include "ui/gfx.h"

using namespace ui;

static uint32_t drawnVersion = 0;
static int shown = -1;

// The quote to show; next = move on to the next configured one
static int pick(bool next) {
  if (cfg.mkFocus >= 0 && cfg.mkFocus < MK_MAX && cfg.mk[cfg.mkFocus].src) return shown = cfg.mkFocus;
  int start = next ? shown + 1 : max(shown, 0);
  for (int k = 0; k < MK_MAX; k++) {
    int i = (start + k) % MK_MAX;
    if (cfg.mk[i].src) return shown = i;
  }
  return shown = -1;
}

void tickerEnter() { pick(true); }
bool tickerCycles() { return mkCount() > 1 && cfg.mkFocus < 0; }

void tickerDraw(bool full) {
  int i = shown >= 0 && cfg.mk[shown].src ? shown : pick(false);
  if (!full && drawnVersion == mkVersion) return;
  if (!capturing()) drawnVersion = mkVersion;
  if (!full) tft.fillRect(0, 0, W, H, BG);
  if (i < 0) return;
  const MkState &m = mk[i];
  const int R = W - PAD;
  // name on the left, time of the quote on the right; the name gets the space that is left
  int timeW = 0;
  if (m.valid && m.quoteTime) {
    struct tm u;
    localtime_r(&m.quoteTime, &u);
    timeW = text(hhmm(u.tm_hour * 60 + u.tm_min), R, TITLE_Y - 1, RIGHT, L3, BG, F_T13) + 10;
  }
  text(fit(cfg.mk[i].name, R - PAD - timeW, F_T20), PAD, TITLE_Y, LEFT, L1, BG, F_T20);
  if (!m.valid) {
    wrap(m.err[0] ? m.err : T(S_MK_QUOTE_LOADING), 120, H / 2, 200, 20, 3, m.err[0] ? ORANGE : L2, BG, F_T16);
    return;
  }
  float c = mkChange(i);
  uint16_t col = trendColor(c);
  // price large, currency small next to it
  String p = mkPrice(i, false);
  const char *cs = mkCurrencySign(m.cur);
  int wc = width(cs, F_T20) + 6;
  const uint8_t *pf = width(p.c_str(), F_NUM_L) + wc <= W - 2 * PAD ? F_NUM_L : F_NUM_M;
  const int D = XH / 5;  // price and change lower on higher displays, the rest goes to the chart
  int wp = text(p, PAD - 2, 84 + D, LEFT, L1, BG, pf);
  text(cs, PAD - 2 + wp + 6, 84 + D, LEFT, L2, BG, F_T20);
  // change as a pill, then the absolute change and the period
  char d[24];
  mkFormat(m.last - m.ref, d, sizeof(d), true);
  String pct = percent(c);
  int pw = width(pct.c_str(), F_T13) + 16;
  card(PAD, 96 + D, pw, 22, 6, col);
  text(pct, PAD + pw / 2, 112 + D, CENTER, L1, col, F_T13);
  int wa = text(String(d) + " " + cs, PAD + pw + 8, 112 + D, LEFT, col, BG, F_T13);
  text(T(cfg.mk[i].src == MK_KRAKEN ? S_MK_24H : S_TODAY), PAD + pw + 8 + wa + 6, 112 + D, LEFT, L2, BG, F_T13);

  const int X0 = PAD, X1 = R, Y0 = 130 + D, Y1 = 186 + XH * 3 / 4, FOOT = 222 + XH * 4 / 5;
  mkChart(m, X0, Y0, X1, Y1, col, BG, true, 2.2f, true);
  tft.drawFastHLine(X0, Y1 + 3, X1 - X0 + 1, SEP);
  mkAxis(m, X0, X1, Y1 + 16, L3);
  // high and low
  char h[24], l[24];
  mkFormat(m.hi, h, sizeof(h));
  mkFormat(m.lo, l, sizeof(l));
  int w = text(T(S_MK_HIGH), PAD, FOOT, LEFT, L2, BG, F_T13);
  text(h, PAD + w + 6, FOOT, LEFT, L1, BG, F_T13);
  int wl = text(l, R, FOOT, RIGHT, L1, BG, F_T13);
  text(T(S_MK_LOW), R - wl - 6, FOOT, RIGHT, L2, BG, F_T13);
}
