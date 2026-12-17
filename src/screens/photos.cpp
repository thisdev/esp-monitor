// Photo album: full-screen pictures from the flash file system with the time in a small pill.
//
// Photos are stored raw: 240×240 pixels RGB565, high byte first (115,200 bytes). The web
// interface converts them in the browser, so the device needs no JPEG decoder and its RAM stays
// free for TLS.
#include <LittleFS.h>

#include "screens/screens.h"
#include "ui/gfx.h"
#include "sources/photos.h"

using namespace ui;

static int nextIndex = 0, shownIndex = 0;

bool photoAvailable() { return photoCount() > 0; }
bool photoCycles() { return photoCount() > 1; }

static void clockPill() {
  if (!timeValid) return;
  String t = hhmm(now.tm_hour * 60 + now.tm_min);
  int w = width(t.c_str(), F_T16) + 20;
  card(W - PAD - w, 196, w, 28, 14, TFT_BLACK, TFT_BLACK);
  text(t, W - PAD - w / 2, 215, CENTER, L1, TFT_BLACK, F_T16);
}

static void emptyState() {
  title(T(S_PHOTOS));
  card(10, 40, 220, 186, 18, CARD);
  // symbol: two mountains and a sun
  tft.fillSmoothRoundRect(92, 82, 56, 44, 8, CARD2, CARD);
  tft.fillTriangle(98, 120, 114, 98, 128, 120, L3);
  tft.fillTriangle(116, 120, 130, 104, 142, 120, L2);
  tft.fillSmoothCircle(132, 93, 4, YELLOW, CARD2);
  wrap(T(S_NO_PHOTOS), 120, 156, 190, 20, 3, L2, CARD, F_T13);
}

void photoDraw(bool full) {
  if (!full) {
    if (newMinute()) clockPill();
    return;
  }
  int n = photoCount();
  if (!n) return emptyState();
  if (!capturing()) {  // a screenshot shows the picture that is on the display
    shownIndex = nextIndex % n;
    nextIndex = shownIndex + 1;
  }
  String path = photoPath(shownIndex % n);
  File f = LittleFS.open(path, "r");
  if (!f) return;
  if (capturing()) {
    // file and sprite both hold display byte order: copy the rows of this strip directly
    f.seek((size_t)cap->top() * 480);
    f.read((uint8_t *)cap->pixels(), (size_t)cap->rows() * 480);
  } else {
    const int LINES = 4;
    uint16_t *buf = (uint16_t *)malloc(240 * LINES * 2);
    if (!buf) {
      f.close();
      return;
    }
    tft.setSwapBytes(false);
    for (int y = 0; y < 240; y += LINES) {
      if (f.read((uint8_t *)buf, 240 * LINES * 2) != 240 * LINES * 2) break;
      tft.pushImage(0, y, 240, LINES, buf);
      yield();
    }
    free(buf);
  }
  f.close();
  clockPill();
}
