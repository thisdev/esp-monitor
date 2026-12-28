// What the shared code draws on, and off-screen drawing in horizontal strips.
//
// StripCanvas: the display of the SmallTV-Ultra has no MISO line, so its frame buffer cannot be read
// back, and a full 240×240 sprite (112 KB) does not fit into RAM. A StripCanvas is a 240×16 sprite
// (7.5 KB) that takes screen coordinates: every drawing call is shifted by the strip's top edge, anything outside the
// strip is clipped. Drawing a screen once per strip therefore renders the whole picture.
//
// Used for screenshots (display.cpp) and for composited screens (home.cpp), where anti-aliased
// text and shapes blend with the real background via readPixel().
//
// Calls the library makes internally (depth > 0) are already shifted; the base class functions
// (anti-aliasing, wedges) see the full 240 px window.
#pragma once
#include <TFT_eSPI.h>

// Size of the picture in pixels. The shared code always works on a layout grid 240 units wide
// (ui::W × ui::H in gfx.h); on a board with a finer picture a unit is larger than a pixel.
#ifndef FRAME_BUFFER
#define FRAME_BUFFER 0
#endif
#ifndef SCREEN_W
#define SCREEN_W 240
#define SCREEN_H 240
#endif

namespace ui {
static constexpr float UNIT = SCREEN_W / 240.0f;  // pixels per layout unit
// Layout units → pixels
static inline int px(int v) { return SCREEN_W == 240 ? v : (int)lroundf(v * UNIT); }
}  // namespace ui

#if FRAME_BUFFER
// Boards with FRAME_BUFFER=1: a picture in memory that the board brings to its display
// (boards/board.h). It takes the drawing calls of TFT_eSPI in layout units and draws them in pixels,
// so shapes and text are as fine as the display and not an enlarged picture.
//
// Not a subclass of TFT_eSPI: the library calls its own functions internally, always in pixels.
class Canvas {
 public:
  bool begin() { return sprite.createSprite(SCREEN_W, SCREEN_H); }
  TFT_eSprite &pixelTarget() { return sprite; }  // the same picture, in pixels
  // RGB565 with the bytes swapped (display order), SCREEN_W × SCREEN_H
  uint16_t *pixels() { return (uint16_t *)sprite.getPointer(); }
  // The interface of a StripCanvas: here one strip is the whole picture
  int top() const { return 0; }
  int rows() const { return SCREEN_H; }

  uint16_t color565(uint8_t r, uint8_t g, uint8_t b) { return sprite.color565(r, g, b); }
  uint16_t alphaBlend(uint8_t alpha, uint16_t fg, uint16_t bg) { return sprite.alphaBlend(alpha, fg, bg); }

  void fillScreen(uint32_t c) { sprite.fillRect(0, 0, SCREEN_W, SCREEN_H, c); }
  // Rounds the edges, not the size: areas side by side leave no gap
  void fillRect(float x, float y, float w, float h, uint32_t c) {
    int x0 = edge(x), y0 = edge(y);
    sprite.fillRect(x0, y0, edge(x + w) - x0, edge(y + h) - y0, c);
  }
  void drawRect(float x, float y, float w, float h, uint32_t c) {
    int x0 = edge(x), y0 = edge(y);
    sprite.drawRect(x0, y0, edge(x + w) - x0, edge(y + h) - y0, c);
  }
  void drawFastHLine(float x, float y, float w, uint32_t c) {
    int x0 = edge(x);
    sprite.fillRect(x0, edge(y), edge(x + w) - x0, HAIR, c);
  }
  void drawFastVLine(float x, float y, float h, uint32_t c) {
    int y0 = edge(y);
    sprite.fillRect(edge(x), y0, HAIR, edge(y + h) - y0, c);
  }
  void drawPixel(float x, float y, uint32_t c) { sprite.fillRect(edge(x), edge(y), HAIR, HAIR, c); }
  void drawLine(float x0, float y0, float x1, float y1, uint32_t c) {
    sprite.drawLine(lroundf(mid(x0)), lroundf(mid(y0)), lroundf(mid(x1)), lroundf(mid(y1)), c);
  }
  void drawWideLine(float x0, float y0, float x1, float y1, float w, uint32_t c, uint32_t bg = ANY) {
    sprite.drawWideLine(mid(x0), mid(y0), mid(x1), mid(y1), w * ui::UNIT, c, bg);
  }
  void drawWedgeLine(float x0, float y0, float x1, float y1, float r0, float r1, uint32_t c, uint32_t bg = ANY) {
    sprite.drawWedgeLine(mid(x0), mid(y0), mid(x1), mid(y1), r0 * ui::UNIT, r1 * ui::UNIT, c, bg);
  }
  void drawSpot(float x, float y, float r, uint32_t c, uint32_t bg = ANY) {
    sprite.drawSpot(mid(x), mid(y), r * ui::UNIT, c, bg);
  }
  void fillSmoothCircle(float x, float y, float r, uint32_t c, uint32_t bg = ANY) { drawSpot(x, y, r, c, bg); }
  void drawSmoothCircle(float x, float y, float r, uint32_t c, uint32_t bg) {
    drawSmoothArc(x, y, r + 0.5f, r - 0.5f, 0, 360, c, bg);
  }
  void drawSmoothArc(float x, float y, float r, float ir, uint32_t from, uint32_t to, uint32_t c, uint32_t bg,
                     bool roundEnds = false) {
    sprite.drawSmoothArc(lroundf(mid(x)), lroundf(mid(y)), lroundf(r * ui::UNIT), lroundf(ir * ui::UNIT), from, to, c,
                         bg, roundEnds);
  }
  void fillSmoothRoundRect(float x, float y, float w, float h, float r, uint32_t c, uint32_t bg = ANY) {
    int x0 = edge(x), y0 = edge(y);
    sprite.fillSmoothRoundRect(x0, y0, edge(x + w) - x0, edge(y + h) - y0, lroundf(r * ui::UNIT), c, bg);
  }
  void drawCircle(float x, float y, float r, uint32_t c) {
    sprite.drawCircle(lroundf(mid(x)), lroundf(mid(y)), lroundf(r * ui::UNIT), c);
  }
  void fillCircle(float x, float y, float r, uint32_t c) {
    sprite.fillCircle(lroundf(mid(x)), lroundf(mid(y)), lroundf(r * ui::UNIT), c);
  }
  void drawRoundRect(float x, float y, float w, float h, float r, uint32_t c) {
    int x0 = edge(x), y0 = edge(y);
    sprite.drawRoundRect(x0, y0, edge(x + w) - x0, edge(y + h) - y0, lroundf(r * ui::UNIT), c);
  }
  void fillRoundRect(float x, float y, float w, float h, float r, uint32_t c) {
    int x0 = edge(x), y0 = edge(y);
    sprite.fillRoundRect(x0, y0, edge(x + w) - x0, edge(y + h) - y0, lroundf(r * ui::UNIT), c);
  }
  void drawTriangle(float x0, float y0, float x1, float y1, float x2, float y2, uint32_t c) {
    sprite.drawTriangle(lroundf(mid(x0)), lroundf(mid(y0)), lroundf(mid(x1)), lroundf(mid(y1)), lroundf(mid(x2)),
                        lroundf(mid(y2)), c);
  }
  void fillTriangle(float x0, float y0, float x1, float y1, float x2, float y2, uint32_t c) {
    sprite.fillTriangle(lroundf(mid(x0)), lroundf(mid(y0)), lroundf(mid(x1)), lroundf(mid(y1)), lroundf(mid(x2)),
                        lroundf(mid(y2)), c);
  }

 private:
  static const uint32_t ANY = 0x00FFFFFF;  // blend with what is there
  static constexpr int HAIR = (int)(ui::UNIT + 0.5f);  // thickness of a line of one unit
  // A position is either the edge of a pixel (rectangles) or its middle (circles, lines)
  static int edge(float v) { return lroundf(v * ui::UNIT); }
  static float mid(float v) { return (v + 0.5f) * ui::UNIT - 0.5f; }

  // The library wants a display behind a sprite. It is never started or drawn on.
  static TFT_eSPI *base() {
    static TFT_eSPI none;
    return &none;
  }
  TFT_eSprite sprite{base()};
};
typedef Canvas Display;      // what the shared code draws on (ui::lcd)
typedef Canvas StripCanvas;  // the picture can be read back, nothing needs strips

namespace ui {
static inline TFT_eSprite &pixelTarget(Canvas &c) { return c.pixelTarget(); }
}  // namespace ui
#else
typedef TFT_eSPI Canvas;
typedef TFT_eSPI Display;

namespace ui {
static inline TFT_eSPI &pixelTarget(TFT_eSPI &t) { return t; }
}  // namespace ui

class StripCanvas : public TFT_eSprite {
 public:
  explicit StripCanvas(TFT_eSPI *parent) : TFT_eSprite(parent) {}

  bool begin(int h) {
    if (!createSprite(240, h)) return false;
    stripH = h;
    screenView();
    return true;
  }
  // Move to the strip starting at y0 and clear it to black
  void setStrip(int y0) {
    off = y0;
    memset(getPointer(), 0, 240 * stripH * 2);
    screenView();
  }
  int top() const { return off; }
  int rows() const { return stripH; }
  // Pixel buffer: rows() × 240 pixels, RGB565 with the bytes swapped (display order)
  uint16_t *pixels() { return (uint16_t *)getPointer(); }

  void drawPixel(int32_t x, int32_t y, uint32_t c) override {
    In g(*this);
    TFT_eSprite::drawPixel(x, g.y(y), c);
  }
  void drawChar(int32_t x, int32_t y, uint16_t ch, uint32_t c, uint32_t bg, uint8_t size) override {
    In g(*this);
    TFT_eSprite::drawChar(x, g.y(y), ch, c, bg, size);
  }
  int16_t drawChar(uint16_t uni, int32_t x, int32_t y, uint8_t font) override {
    In g(*this);
    return TFT_eSprite::drawChar(uni, x, g.y(y), font);
  }
  int16_t drawChar(uint16_t uni, int32_t x, int32_t y) override {
    In g(*this);
    return TFT_eSprite::drawChar(uni, x, g.y(y));
  }
  void drawLine(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t c) override {
    In g(*this);
    TFT_eSprite::drawLine(x0, g.y(y0), x1, g.y(y1), c);
  }
  void drawFastVLine(int32_t x, int32_t y, int32_t h, uint32_t c) override {
    In g(*this);
    TFT_eSprite::drawFastVLine(x, g.y(y), h, c);
  }
  void drawFastHLine(int32_t x, int32_t y, int32_t w, uint32_t c) override {
    In g(*this);
    TFT_eSprite::drawFastHLine(x, g.y(y), w, c);
  }
  void fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t c) override {
    In g(*this);
    TFT_eSprite::fillRect(x, g.y(y), w, h, c);
  }
  void setWindow(int32_t x0, int32_t y0, int32_t x1, int32_t y1) override {
    In g(*this);
    TFT_eSprite::setWindow(x0, g.y(y0), x1, g.y(y1));
  }
  uint16_t readPixel(int32_t x, int32_t y) override {
    In g(*this);
    return TFT_eSprite::readPixel(x, g.y(y));
  }

 private:
  int off = 0, stripH = 0, depth = 0;

  // Window for outside callers: the whole screen in screen coordinates
  void screenView() {
    _vpX = _vpY = 0;
    _vpW = _vpH = 240;
    _xDatum = _yDatum = 0;
    _vpDatum = _vpOoB = false;
  }
  // A call into the sprite implementation: there, the strip is in buffer coordinates
  struct In {
    StripCanvas &c;
    bool outer;
    explicit In(StripCanvas &cv) : c(cv), outer(cv.depth == 0) {
      if (c.depth++ == 0) c._vpH = c.stripH;
    }
    ~In() {
      if (--c.depth == 0) c._vpH = 240;
    }
    int32_t y(int32_t v) const { return outer ? v - c.off : v; }
  };
};
#endif  // FRAME_BUFFER
