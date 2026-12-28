#include "ui/display.h"

#include "boards/board.h"
#include "core/config.h"
#include "ui/gfx.h"

using namespace ui;

static ScreenId current = SCR_HOME;
static uint32_t screenSince = 0;
static bool wasNight = false;

// ---------------------------------------------------------------- brightness
static uint8_t blCurrent = 0;
static uint32_t previewUntil = 0;
static uint8_t previewLevel = 0;

static void setBacklight(uint8_t level) {
  blCurrent = level;
  board::backlight(level);
}

static void fade(uint8_t to, uint16_t ms) {
  int from = blCurrent, steps = 12;
  for (int i = 1; i <= steps; i++) {
    setBacklight(from + (to - from) * i / steps);
    delay(ms / steps);
  }
}

bool displayIsNight() {
  if (!cfg.nightEn || !timeValid || cfg.nightStart == cfg.nightEnd) return false;
  int m = now.tm_hour * 60 + now.tm_min;
  if (cfg.nightStart < cfg.nightEnd) return m >= cfg.nightStart && m < cfg.nightEnd;
  return m >= cfg.nightStart || m < cfg.nightEnd;
}

uint8_t displayBrightness() { return blCurrent; }

void displayPreviewBrightness(uint8_t level) {
  previewLevel = level;
  previewUntil = millis() + 10000;
  setBacklight(level);
}

// A tap at night lights the display up for a while
static const uint32_t AWAKE_MS = 30000;
static uint32_t awakeSince = 0;
static bool awake = false;

static uint8_t targetBrightness() {
  if (previewUntil && (int32_t)(millis() - previewUntil) < 0) return previewLevel;
  previewUntil = 0;
  return displayIsNight() && !awake ? cfg.nightBrightness : cfg.brightness;
}

// ---------------------------------------------------------------- notification
static String notifyText;
static uint32_t notifyUntil = 0, notifyStart = 0;
static uint16_t notifyColor;

// A card in the style of an iOS notification, with the remaining time as a thin line
static void notifyDraw(bool full) {
  const int X = 10, W = 220;
  static int H = 0, Y = 0;
  if (full) {
    int lines = wrap(notifyText.c_str(), 120, 0, W - 32, 26, 5, L1, CARD, F_T20, true);
    H = 58 + lines * 26 + 10;
    Y = (ui::H - H) / 2;
    card(X, Y, W, H, 20, CARD);
    // app icon: coloured square with a bell
    card(X + 14, Y + 14, 22, 22, 6, notifyColor, CARD);
    tft.fillSmoothCircle(X + 25, Y + 24, 5, L1, notifyColor);
    tft.fillRect(X + 20, Y + 24, 11, 4, L1);
    tft.fillSmoothCircle(X + 25, Y + 30, 1.6f, L1, notifyColor);
    text(T(S_MESSAGE), X + 44, Y + 29, LEFT, L2, CARD, F_T11);
    text(T(S_NOW_LOWER), X + W - 14, Y + 29, RIGHT, L3, CARD, F_T11);
    wrap(notifyText.c_str(), 120, Y + 66, W - 32, 26, 5, L1, CARD, F_T20);
  }
  uint32_t total = notifyUntil - notifyStart, left = notifyUntil - millis();
  int w = (int32_t)left > 0 ? (long)left * (W - 40) / total : 0;
  tft.fillRect(X + 20, Y + H - 8, w, 2, notifyColor);
  tft.fillRect(X + 20 + w, Y + H - 8, W - 40 - w, 2, CARD2);
}

// ---------------------------------------------------------------- drawing
// Release the glyph tables after every draw: TLS connections need every kilobyte, and loading
// them again from flash takes microseconds.
static void drawScreen(bool full) {
  screenAt(current).draw(full);
  releaseFont();
  board::show();
}

static bool available(ScreenId id) { return !screenAt(id).available || screenAt(id).available(); }

static void drawFull() {
  tft.fillScreen(BG);
  readTime();
  drawScreen(true);
  prevSec = now.tm_sec;
  prevMin = now.tm_min;
  prevDay = now.tm_yday;
}

static void switchTo(ScreenId id, bool withFade = true) {
  uint8_t target = targetBrightness();
  if (withFade && blCurrent) fade(0, 150);
  current = id;
  screenSince = millis();
  initColors();
  drawFull();
  if (withFade) fade(target, 200);
  else setBacklight(target);
}

void displayShow(ScreenId id) {
  if (id >= screenCount()) return;
  notifyUntil = 0;
  if (screenAt(id).enter) screenAt(id).enter();  // like the rotation: e.g. the next quote
  switchTo(id);
}

void displayRefresh() {
  if (notifyUntil) return;
  switchTo(current);
}

ScreenId displayCurrent() { return current; }

bool displayUses(ScreenId id) {
  if (id == current) return true;
  return cfg.screens[id].en && !(cfg.nightClockOnly && displayIsNight() && !awake);
}

static ScreenId nextScreen() {
  for (int i = 1; i <= screenCount(); i++) {
    ScreenId id = (ScreenId)((current + i) % screenCount());
    if (cfg.screens[id].en && available(id)) return id;
  }
  return SCR_HOME;
}

void displaySettingsChanged() {
  bool nightClock = cfg.nightClockOnly && displayIsNight();
  if (notifyUntil || nightClock || (cfg.screens[current].en && available(current))) return displayRefresh();
  ScreenId nx = nextScreen();
  if (screenAt(nx).enter) screenAt(nx).enter();
  switchTo(nx);
}

void displayNotify(const String &text, uint16_t seconds, uint32_t color) {
  notifyText = text;
  notifyColor = rgb(color);
  notifyStart = millis();
  notifyUntil = notifyStart + seconds * 1000UL;
  uint8_t target = max<uint8_t>(targetBrightness(), 60);  // readable at night, too
  if (blCurrent) fade(0, 120);
  tft.fillScreen(BG);
  notifyDraw(true);
  releaseFont();
  board::show();
  fade(target, 150);
}

void displayLoop() {
  readTime();

  // A tap closes a notification, lights up the dimmed display at night, or shows the next screen
  if (board::tapped()) {
    bool stay = notifyUntil || (displayIsNight() && !awake);
    ScreenId nx = stay ? current : nextScreen();
    if (!stay && screenAt(nx).enter) screenAt(nx).enter();
    notifyUntil = 0;
    awake = displayIsNight();
    awakeSince = millis();
    switchTo(nx, false);
    return;
  }

  if (notifyUntil) {
    if ((int32_t)(millis() - notifyUntil) >= 0) {
      notifyUntil = 0;
      switchTo(current);
    } else if (now.tm_sec != prevSec) {
      notifyDraw(false);
      board::show();
      prevSec = now.tm_sec;
    }
    return;
  }

  bool night = displayIsNight();
  if (night != wasNight) {
    wasNight = night;
    if (night && cfg.nightClockOnly) switchTo(SCR_BIGCLOCK);
    else switchTo(cfg.screens[current].en ? current : nextScreen());
    return;
  }

  if (awake && millis() - awakeSince >= AWAKE_MS) {
    awake = false;
    if (night && cfg.nightClockOnly) {
      switchTo(SCR_BIGCLOCK);
      return;
    }
  }

  uint8_t target = targetBrightness();
  if (target != blCurrent) setBacklight(target);

  bool hold = night && cfg.nightClockOnly;
  if (!hold && millis() - screenSince >= cfg.screens[current].sec * 1000UL) {
    ScreenId nx = nextScreen();
    const Screen &s = screenAt(nx);
    if (s.enter) s.enter();
    // Only one screen enabled: redraw it only if it has something new to show
    if (nx != current || (s.cycles && s.cycles())) {
      switchTo(nx);
      return;
    }
    screenSince = millis();
  }

  if (now.tm_sec != prevSec) {
    drawScreen(false);
    prevSec = now.tm_sec;
    prevMin = now.tm_min;
    prevDay = now.tm_yday;
  }
}

void displayMessage(const char *title, const char *line1, const char *line2) {
  initColors();
  tft.fillScreen(BG);
  const int y = H / 2;
  text(title, 120, y - 20, CENTER, ACC, BG, F_T20);
  if (line1) text(fit(line1, 216, F_T16), 120, y + 12, CENTER, L1, BG, F_T16);
  if (line2) text(fit(line2, 216, F_T13), 120, y + 36, CENTER, L2, BG, F_T13);
  releaseFont();
  board::show();
  if (!blCurrent) setBacklight(cfg.brightness ? cfg.brightness : 120);
}

void displayInit() {
  board::begin();
  initColors();
}

// ---------------------------------------------------------------- screenshot
// Draws the current screen (or the notification) once more, strip by strip, into an off-screen
// canvas and streams it as a 24-bit BMP, bottom row first as BMP expects. The display itself is
// not touched. Screens that keep state between draws must not change it while capturing().
typedef void (*CaptureSink)(const uint8_t *data, size_t len, void *ctx);
static const int RB = 4;  // rows per network packet

static void bmpHeader(CaptureSink sink, void *ctx) {
  uint8_t h[54] = {'B', 'M'};
  auto put32 = [&](int at, uint32_t v) {
    for (int i = 0; i < 4; i++) h[at + i] = v >> (8 * i);
  };
  put32(2, DISPLAY_BMP_SIZE);
  put32(10, 54);   // offset of the pixel data
  put32(14, 40);   // BITMAPINFOHEADER
  put32(18, SCREEN_W);
  put32(22, SCREEN_H);  // positive: bottom row first
  h[26] = 1;       // planes
  h[28] = 24;      // bits per pixel
  put32(34, SCREEN_W * SCREEN_H * 3);
  sink(h, sizeof(h), ctx);
}

// Sends the given rows of a picture, the last one first. out: room for RB rows
static void bmpRows(const uint16_t *img, int rows, uint8_t *out, CaptureSink sink, void *ctx) {
  for (int r0 = rows - 1; r0 >= 0; r0 -= RB) {
    uint8_t *o = out;
    for (int r = r0; r > r0 - RB && r >= 0; r--) {
      for (int x = 0; x < SCREEN_W; x++) {
        uint16_t p = img[r * SCREEN_W + x];
        p = (p >> 8) | (p << 8);
        uint8_t R = p >> 11, G = (p >> 5) & 63, B = p & 31;
        *o++ = (B << 3) | (B >> 2);
        *o++ = (G << 2) | (G >> 4);
        *o++ = (R << 3) | (R >> 2);
      }
    }
    sink(out, o - out, ctx);
  }
}

#if FRAME_BUFFER
// Here the screen is drawn in one go. The picture for the display is kept meanwhile: the screenshot
// may show another language or time of day.
bool displayCapture(CaptureSink sink, void *ctx) {
  const size_t bytes = SCREEN_W * SCREEN_H * 2;
  uint8_t *out = (uint8_t *)malloc(SCREEN_W * 3 * RB), *keep = (uint8_t *)malloc(bytes);
  if (out && keep && lcd.pixels()) {
    memcpy(keep, lcd.pixels(), bytes);
    readTime();
    cap = &lcd;
    lcd.fillScreen(BG);
    if (notifyUntil) notifyDraw(true);
    else screenAt(current).draw(true);
    releaseFont();
    cap = nullptr;
    bmpHeader(sink, ctx);
    bmpRows(lcd.pixels(), SCREEN_H, out, sink, ctx);
    memcpy(lcd.pixels(), keep, bytes);
  }
  bool ok = out && keep;
  free(out);
  free(keep);
  return ok;
}
#else
bool displayCapture(CaptureSink sink, void *ctx) {
  const int SH = 16;  // strip height
  StripCanvas canvas(&lcd);
  if (!canvas.begin(SH)) return false;
  uint8_t *out = (uint8_t *)malloc(SCREEN_W * 3 * RB);
  if (!out) return false;

  bmpHeader(sink, ctx);
  readTime();
  cap = &canvas;
  for (int s = 240 / SH - 1; s >= 0; s--) {
    gfx = &canvas;
    canvas.setStrip(s * SH);
    if (notifyUntil) notifyDraw(true);
    else screenAt(current).draw(true);
    gfx = &lcd;
    bmpRows(canvas.pixels(), SH, out, sink, ctx);
    yield();
  }
  cap = nullptr;
  gfx = &lcd;
  if (canvas.fontLoaded) canvas.unloadFont();  // glyph metrics live on the heap
  free(out);
  return true;
}
#endif
