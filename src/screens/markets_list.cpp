// Markets: all quotes as a list with a small chart and the change as a coloured pill
// (like the Apple Stocks watchlist).
#include "core/config.h"
#include "screens/chart.h"
#include "screens/screens.h"
#include "ui/gfx.h"

using namespace ui;

static uint32_t drawnVersion = 0;

void marketsDraw(bool full) {
  if (!full && drawnVersion == mkVersion) return;
  if (!capturing()) drawnVersion = mkVersion;
  if (!full) tft.fillRect(0, 0, W, H, BG);
  title(T(S_MARKETS));
  time_t upd = 0;
  int idx[MK_MAX], n = 0;
  for (int i = 0; i < MK_MAX; i++)
    if (cfg.mk[i].src) {
      idx[n++] = i;
      upd = max(upd, mk[i].updated);
    }
  if (upd) {
    struct tm u;
    localtime_r(&upd, &u);
    text(hhmm(u.tm_hour * 60 + u.tm_min), W - PAD, TITLE_Y - 1, RIGHT, L3, BG, F_T13);
  }
  if (!n) return;
  const int TOP = 38 + XH / 8, AV = SAFE_B - TOP;
  int RH = min(48 + XH / 8, AV / n), y0 = TOP + (n < 4 ? 0 : (AV - RH * n) / 2);
  bool big = RH >= 42;
  const uint8_t *fn = big ? F_T16 : F_T13;
  int pw = big ? 60 : 54, ph = big ? 19 : 16;
  const int R = W - PAD;
  for (int r = 0; r < n; r++) {
    int i = idx[r], y = y0 + r * RH, mid = y + RH / 2;
    const MkState &m = mk[i];
    int b1 = mid - (big ? 3 : 2), b2 = mid + (big ? 15 : 12);
    text(fit(cfg.mk[i].name, 96, fn), PAD, b1, LEFT, L1, BG, fn);
    if (!m.valid) {
      text(m.err[0] ? fit(m.err, 120, F_T11) : String(T(S_MK_LOADING)), PAD, b2, LEFT, m.err[0] ? ORANGE : L3, BG, F_T11);
    } else {
      String sub = mkSourceName(cfg.mk[i].src);
      if (m.err[0]) sub += String(" · ") + T(S_MK_STALE);
      text(sub, PAD, b2, LEFT, m.err[0] ? ORANGE : L2, BG, F_T11);
      float c = mkChange(i);
      uint16_t col = trendColor(c);
      int wp = text(mkPrice(i, false), R, b1, RIGHT, L1, BG, fn);
      int sx1 = min(160, R - max(wp, pw) - 10);
      if (sx1 - 112 >= 24) mkChart(m, 112, mid - (big ? 12 : 10), sx1, mid + (big ? 12 : 10), col, BG, false, 1.5f, false, 3);
      int py = b1 + (big ? 5 : 4);
      card(R - pw, py, pw, ph, 5, col);
      text(percent(c), R - pw / 2, py + ph - (big ? 5 : 4), CENTER, L1, col, F_T11);
    }
    if (r < n - 1) tft.drawFastHLine(PAD, y + RH - 1, W - 2 * PAD, SEP);
  }
}
