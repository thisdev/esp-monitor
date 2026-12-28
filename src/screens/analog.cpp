// Analogue clock with a thin seconds hand. Only the hands are redrawn every second.
#include "screens/screens.h"
#include "sources/weather.h"
#include "ui/gfx.h"

using namespace ui;

static const int CX = 120, CY = 120 + XH / 10;
static const bool BELOW = XH >= 40;  // date and temperature fit below the clock
static float drawn[3] = {-1, -1, -1};  // angles of the hands on the display (hour, minute, second)

static void hand(int which, float a, uint16_t col) {
  float s = sinf(a), c = -cosf(a);
  uint32_t bg = col == BG ? BG : below(BG);  // erasing: the edges too
  if (which == 2) {  // seconds: thin, with a counterweight
    tft.drawWedgeLine(CX - s * 20, CY - c * 20, CX + s * 96, CY + c * 96, 1.6f, 0.9f, col, bg);
    return;
  }
  float len = which == 0 ? 54 : 86, w = which == 0 ? 4.0f : 3.2f;
  // short thin neck, then the wide blade
  tft.drawWideLine(CX, CY, CX + s * 16, CY + c * 16, 2.2f, col, bg);
  tft.drawWedgeLine(CX + s * 16, CY + c * 16, CX + s * len, CY + c * len, w, w * 0.85f, col, bg);
}

static void numbers() {
  static const char *const NUM[] = {"12", "3", "6", "9"};
  static const int NX[] = {120, 201, 120, 39}, NY[] = {CY - 66, CY + 7, CY + 82, CY + 7};
  for (int i = 0; i < 4; i++) text(NUM[i], NX[i], NY[i], CENTER, L1, BG, F_T20);
}

static void face() {
  for (int i = 0; i < 60; i++) {
    float a = i * PI / 30, s = sinf(a), c = -cosf(a);
    bool h = i % 5 == 0;
    float r0 = h ? 98 : 104, r1 = 110, w = h ? 1.6f : 0.6f;
    tft.drawWedgeLine(CX + s * r0, CY + c * r0, CX + s * r1, CY + c * r1, w, w, h ? L1 : L3, BG);
  }
  numbers();
}

void analogDraw(bool full) {
  if (full) face();
  if (!timeValid) return;
  const float P = (float)PI;
  float a[3] = {(now.tm_hour % 12 + now.tm_min / 60.0f) * P / 6, (now.tm_min + now.tm_sec / 60.0f) * P / 30,
                now.tm_sec * P / 30};
  if (!full) {
    for (int i = 2; i >= 0; i--)
      if (drawn[i] >= 0) hand(i, drawn[i], BG);  // erase the old hands
    numbers();                                  // a hand may have covered one
  }
  if (BELOW) {
    if (full || newDay()) {
      String s = dateText(now, false);
      if (wx.cur.valid) s += " · " + temp(wx.cur.t10);
      tft.fillRect(0, CY + 118, W, H - CY - 118, BG);
      text(s, 120, H - 25, CENTER, L2, BG, F_T16);
    }
  } else if (timeValid) {
    text(dateText(now, false), 120, 86, CENTER, ORANGE, BG, F_T13);
    if (wx.cur.valid) text(temp(wx.cur.t10), 120, 170, CENTER, L2, BG, F_T13);
  }
  hand(0, a[0], L1);
  hand(1, a[1], L1);
  tft.fillSmoothCircle(CX, CY, 4.5f, L1, below(BG));
  hand(2, a[2], ORANGE);
  tft.fillSmoothCircle(CX, CY, 3.5f, ORANGE, below(BG));
  tft.fillSmoothCircle(CX, CY, 1.4f, BG, ORANGE);
  if (!capturing()) memcpy(drawn, a, sizeof(a));
}
