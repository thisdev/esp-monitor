// Weather icons and small symbols, drawn from anti-aliased shapes (no bitmaps).
// Weather icons are designed on a 64-unit grid and scaled with u = size / 64.
#include "sources/weather.h"
#include "ui/gfx.h"

namespace ui {

uint32_t iconBg = BG;
void (*moonHook)(float cx, float cy, float r) = nullptr;

static void cloudShape(float cx, float cy, float u, uint16_t col, bool aa) {
  struct C {
    float x, y, r;
  } cs[] = {{-12, 2, 10}, {2, -6, 14}, {15, 3, 9}};
  for (auto &c : cs) {
    if (aa) tft.fillSmoothCircle(cx + c.x * u, cy + c.y * u, c.r * u, col, iconBg);
    else tft.fillCircle(cx + c.x * u, cy + c.y * u, c.r * u - 1, col);
  }
  if (aa) tft.fillSmoothRoundRect(cx - 22 * u, cy + 1 * u, 46 * u, 11 * u, 5 * u, col, iconBg);
  else tft.fillRoundRect(cx - 22 * u + 1, cy + 1 * u + 1, 46 * u - 2, 11 * u - 2, 4 * u, col);
}

static void cloud(float cx, float cy, float u, uint16_t col) {
  cloudShape(cx, cy, u, col, true);
  cloudShape(cx, cy, u, col, false);  // cover the seams between the anti-aliased parts
}

static void sun(float cx, float cy, float r, float u) {
  for (int i = 0; i < 8; i++) {
    float a = i * PI / 4;
    tft.drawWideLine(cx + cosf(a) * (r + 4 * u), cy + sinf(a) * (r + 4 * u), cx + cosf(a) * (r + 10 * u),
                     cy + sinf(a) * (r + 10 * u), max(2.0f, 3 * u), YELLOW, iconBg);
  }
  tft.fillSmoothCircle(cx, cy, r, YELLOW, iconBg);
}

static void moon(float cx, float cy, float r) {
  if (moonHook) return moonHook(cx, cy, r);
  tft.fillSmoothCircle(cx, cy, r, MOON, iconBg);
  // crescent: cut out with the background colour
  uint16_t cut = iconBg == READ_BACK ? BG : (uint16_t)iconBg;
  tft.fillSmoothCircle(cx + r * 0.5f, cy - r * 0.4f, r * 0.85f, cut, iconBg);
}

static void drops(float cx, float cy, float u, int n, uint16_t col) {
  for (int i = 0; i < n; i++) {
    float x = cx + (i - (n - 1) / 2.0f) * 11 * u;
    tft.drawWideLine(x + 2 * u, cy, x - 2 * u, cy + 9 * u, max(2.0f, 3 * u), col, iconBg);
  }
}

static void flakes(float cx, float cy, float u, int n) {
  for (int i = 0; i < n; i++) {
    float x = cx + (i - (n - 1) / 2.0f) * 11 * u;
    float y = cy + ((i & 1) ? 6 : 2) * u;
    tft.fillSmoothCircle(x, y, max(1.5f, 3 * u), TFT_WHITE, iconBg);
  }
}

void drawIcon(uint8_t icon, int cx, int cy, int size) {
  float u = size / 64.0f;
  switch (icon) {
    case WX_CLEAR_DAY: sun(cx, cy, 14 * u, u); break;
    case WX_CLEAR_NIGHT: moon(cx, cy, 17 * u); break;
    case WX_PARTLY_DAY:
      sun(cx - 9 * u, cy - 9 * u, 11 * u, u * 0.8f);
      cloud(cx + 4 * u, cy + 6 * u, u * 0.85f, CLOUD);
      break;
    case WX_PARTLY_NIGHT:
      moon(cx - 9 * u, cy - 9 * u, 13 * u);
      cloud(cx + 4 * u, cy + 6 * u, u * 0.85f, CLOUD);
      break;
    case WX_CLOUDY:
      cloud(cx + 8 * u, cy - 6 * u, u * 0.7f, CLOUD_DARK);
      cloud(cx - 3 * u, cy + 5 * u, u * 0.85f, CLOUD);
      break;
    case WX_FOG:
      for (int i = 0; i < 4; i++) {
        float y = cy + (i * 9 - 13) * u, w = (i & 1) ? 20 : 24, off = (i & 1) ? 4 : -2;
        tft.drawWideLine(cx - w * u + off * u, y, cx + w * u + off * u, y, max(2.0f, 4 * u), CLOUD_DARK, iconBg);
      }
      break;
    case WX_WIND:
      for (int i = 0; i < 3; i++) {
        float y = cy + (i * 11 - 11) * u, w = i == 1 ? 24 : 18;
        tft.drawWideLine(cx - 22 * u, y, cx + (w - 8) * u, y, max(2.0f, 3 * u), CLOUD, iconBg);
        tft.drawSmoothArc(cx + (w - 8) * u, y - 4 * u, 4 * u + 1, 4 * u - 1, 180, 450, CLOUD, iconBg, true);
      }
      break;
    case WX_RAIN:
      cloud(cx, cy - 6 * u, u, CLOUD);
      drops(cx, cy + 14 * u, u, 3, RAIN);
      break;
    case WX_SLEET:
      cloud(cx, cy - 6 * u, u, CLOUD);
      drops(cx - 6 * u, cy + 14 * u, u, 2, RAIN);
      flakes(cx + 11 * u, cy + 14 * u, u, 1);
      break;
    case WX_SNOW:
      cloud(cx, cy - 6 * u, u, CLOUD);
      flakes(cx, cy + 14 * u, u, 3);
      break;
    case WX_HAIL:
      cloud(cx, cy - 6 * u, u, CLOUD);
      for (int i = 0; i < 3; i++)
        tft.drawSmoothCircle(cx + (i - 1) * 11 * u, cy + (18 + (i & 1) * 4) * u, 3 * u, TFT_WHITE, iconBg);
      break;
    case WX_THUNDER: {
      cloud(cx, cy - 8 * u, u, CLOUD_DARK);
      float w = max(2.0f, 3.5f * u);
      tft.drawWideLine(cx + 3 * u, cy + 6 * u, cx - 4 * u, cy + 17 * u, w, YELLOW, iconBg);
      tft.drawWideLine(cx - 4 * u, cy + 17 * u, cx + 4 * u, cy + 17 * u, w, YELLOW, iconBg);
      tft.drawWideLine(cx + 4 * u, cy + 17 * u, cx - 3 * u, cy + 29 * u, w, YELLOW, iconBg);
      break;
    }
    default:
      cloud(cx, cy, u * 0.85f, CLOUD_DARK);
  }
}

// ------------------------------------------------------------------ small symbols
void icDrop(float cx, float cy, float s, uint16_t c, uint32_t bg) {
  tft.drawWedgeLine(cx, cy - s, cx, cy + s * 0.3f, 0.5f, s * 0.62f, c, bg);
}
void icWind(float cx, float cy, float s, uint16_t c, uint32_t bg) {
  float w = max(1.4f, s * 0.2f);
  tft.drawWideLine(cx - s, cy - s * 0.45f, cx + s * 0.5f, cy - s * 0.45f, w, c, bg);
  tft.drawWideLine(cx - s, cy + 0.05f * s, cx + s, cy + 0.05f * s, w, c, bg);
  tft.drawWideLine(cx - s * 0.6f, cy + s * 0.55f, cx + s * 0.3f, cy + s * 0.55f, w, c, bg);
}
void icThermo(float cx, float cy, float s, uint16_t c, uint32_t bg) {
  tft.drawWideLine(cx, cy - s, cx, cy + s * 0.3f, s * 0.42f, c, bg);
  tft.fillSmoothCircle(cx, cy + s * 0.55f, s * 0.42f, c, bg);
}
void icBolt(float cx, float cy, float s, uint16_t c, uint32_t) {
  tft.fillTriangle(cx + s * 0.25f, cy - s, cx - s * 0.55f, cy + s * 0.15f, cx + s * 0.05f, cy + s * 0.15f, c);
  tft.fillTriangle(cx - s * 0.25f, cy + s, cx + s * 0.55f, cy - s * 0.15f, cx - s * 0.05f, cy - s * 0.15f, c);
}
void icDoor(float cx, float cy, float s, uint16_t c, uint32_t bg) {
  tft.fillSmoothRoundRect(cx - s * 0.6f, cy - s, s * 1.2f, s * 2, s * 0.2f, c, bg);
  tft.fillSmoothCircle(cx + s * 0.28f, cy + s * 0.1f, max(1.0f, s * 0.14f), bg, c);
}
void icPerson(float cx, float cy, float s, uint16_t c, uint32_t bg) {
  tft.fillSmoothCircle(cx, cy - s * 0.45f, s * 0.42f, c, bg);
  tft.fillSmoothRoundRect(cx - s * 0.8f, cy + s * 0.15f, s * 1.6f, s * 0.85f, s * 0.42f, c, bg);
}
void icBulb(float cx, float cy, float s, uint16_t c, uint32_t bg) {
  tft.fillSmoothCircle(cx, cy - s * 0.2f, s * 0.68f, c, bg);
  tft.fillSmoothRoundRect(cx - s * 0.3f, cy + s * 0.45f, s * 0.6f, s * 0.5f, 1, c, bg);
}
void icPlug(float cx, float cy, float s, uint16_t c, uint32_t bg) {
  tft.fillSmoothRoundRect(cx - s * 0.65f, cy - s * 0.3f, s * 1.3f, s * 1.0f, s * 0.3f, c, bg);
  tft.drawWideLine(cx - s * 0.3f, cy - s, cx - s * 0.3f, cy - s * 0.3f, max(1.2f, s * 0.2f), c, bg);
  tft.drawWideLine(cx + s * 0.3f, cy - s, cx + s * 0.3f, cy - s * 0.3f, max(1.2f, s * 0.2f), c, bg);
}
void icLock(float cx, float cy, float s, uint16_t c, uint32_t bg) {
  tft.drawSmoothArc(cx, cy - s * 0.15f, s * 0.5f, s * 0.3f, 90, 270, c, bg, true);
  tft.fillSmoothRoundRect(cx - s * 0.7f, cy - s * 0.15f, s * 1.4f, s * 1.1f, s * 0.2f, c, bg);
}
void icDot(float cx, float cy, float s, uint16_t c, uint32_t bg) { tft.fillSmoothCircle(cx, cy, s * 0.45f, c, bg); }

void tempBar(int x0, int x1, int y, int h, float t0, float t1, uint16_t under) {
  if (x1 - x0 < h) x1 = x0 + h;
  float r = h / 2.0f;
  for (int x = x0 + (int)r; x <= x1 - (int)r; x++) {
    float t = t0 + (t1 - t0) * (x - x0) / (float)max(1, x1 - x0);
    tft.drawFastVLine(x, y, h, tempColor(t));
  }
  tft.fillSmoothCircle(x0 + r, y + r - 0.5f, r, tempColor(t0), below(under));
  tft.fillSmoothCircle(x1 - r, y + r - 0.5f, r, tempColor(t1), below(under));
}

}  // namespace ui
