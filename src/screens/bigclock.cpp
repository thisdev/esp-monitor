// Large clock: hours above minutes in the accent colour. Also used as the night clock.
#include "screens/screens.h"
#include "ui/gfx.h"

using namespace ui;

// The digits are 86 high, on higher displays (larger font) 105
static const int Y_HOUR = XH >= 40 ? 82 + XH : 112, Y_MIN = XH >= 40 ? H - 31 : 222;

void bigClockDraw(bool full) {
  if (!timeValid) {
    if (full) text(T(S_SETTING_TIME), 120, H / 2 + 6, CENTER, L2, BG, F_T16);
    return;
  }
  if (!full && !newMinute()) return;
  char h[3], m[3];
  snprintf(h, sizeof(h), "%02d", now.tm_hour);
  snprintf(m, sizeof(m), "%02d", now.tm_min);
  text(h, 120, Y_HOUR, CENTER, L1, BG, F_CLOCK_XL, true);
  text(m, 120, Y_MIN, CENTER, ACC, BG, F_CLOCK_XL, true);
}
