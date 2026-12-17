// Large clock: hours above minutes in the accent colour. Also used as the night clock.
#include "screens/screens.h"
#include "ui/gfx.h"

using namespace ui;

void bigClockDraw(bool full) {
  if (!timeValid) {
    if (full) text(T(S_SETTING_TIME), 120, 126, CENTER, L2, BG, F_T16);
    return;
  }
  if (!full && !newMinute()) return;
  char h[3], m[3];
  snprintf(h, sizeof(h), "%02d", now.tm_hour);
  snprintf(m, sizeof(m), "%02d", now.tm_min);
  text(h, 120, 112, CENTER, L1, BG, F_CLOCK_XL, true);
  text(m, 120, 222, CENTER, ACC, BG, F_CLOCK_XL, true);
}
