// Off-screen drawing in horizontal strips.
//
// The display has no MISO line, so its frame buffer cannot be read back, and a full 240×240
// sprite (112 KB) does not fit into RAM. A StripCanvas is a 240×16 sprite (7.5 KB) that takes
// screen coordinates: every drawing call is shifted by the strip's top edge, anything outside the
// strip is clipped. Drawing a screen once per strip therefore renders the whole picture.
//
// Used for screenshots (display.cpp) and for composited screens (home.cpp), where anti-aliased
// text and shapes blend with the real background via readPixel().
//
// Calls the library makes internally (depth > 0) are already shifted; the base class functions
// (anti-aliasing, wedges) see the full 240 px window.
#pragma once
#include <TFT_eSPI.h>

// What the shared code draws on (ui::lcd): the display, or for boards with FRAME_BUFFER=1 a picture
// in memory that the board brings to its display (boards/board.h).
#if FRAME_BUFFER
class Display : public TFT_eSprite {
 public:
  Display() : TFT_eSprite(base()) {}

 private:
  // The library wants a display behind a sprite. It is never started or drawn on.
  static TFT_eSPI *base() {
    static TFT_eSPI none;
    return &none;
  }
};
#else
typedef TFT_eSPI Display;
#endif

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
