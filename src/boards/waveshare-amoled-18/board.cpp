// Waveshare ESP32-S3-Touch-AMOLED-1.8: ESP32-S3, 16 MB flash, 8 MB PSRAM, AMOLED 368×448, touch
//
// The 240×240 picture is shown 1.5 times larger (360×360) in the middle of the display.
#include "boards/board.h"

#include <Wire.h>

#include "panel.h"
#include "ui/gfx.h"

namespace board {

static const char MARK[] = BOARD_MARK "waveshare-amoled-18";
const char *const ID = MARK + sizeof(BOARD_MARK) - 1;
const char *const HOSTNAME = "esp-monitor-amoled";

static const int PIN_SDA = 15, PIN_SCL = 14, PIN_TOUCH_INT = 21;
static const uint8_t TOUCH_V1 = 0x38;  // FT3168. Version 2 has a CST816, which is silent while asleep.

static const int IN = 240, OUT = 360;
// Rows of the display that are sent: the picture and room to move it
static const int TOP = 32, ROWS = 384;
static_assert(TOP % 2 == 0 && ROWS % panel::BAND == 0, "whole bands, starting at an even row");

// ---------------------------------------------------------------- picture
// A still picture burns into an AMOLED. So it moves by a pixel or two every few minutes.
static void shift(int &dx, int &dy) {
  uint32_t step = millis() / 180000;
  int a = step % 16, b = step / 3 % 32;
  dx = a < 8 ? a : 16 - a;         // 0 … 8
  dy = 4 + (b < 16 ? b : 32 - b);  // 4 … 20
}

// The colours of RGB565 spread over 32 bits, so that all three can be
// multiplied by up to 32 in one step.
static inline uint32_t spread(uint16_t swapped) {
  uint32_t p = (uint16_t)(swapped >> 8 | swapped << 8);
  return (p | p << 16) & 0x07E0F81F;
}
static inline uint32_t blend(uint32_t a, uint32_t b, uint32_t t) {  // t = 0 → a, 32 → b
  return ((a * (32 - t) + b * t) >> 5) & 0x07E0F81F;
}

// Three pixels from two: where the pixel n of the output lies between two pixels of the input
static inline void source(int n, int &i, uint32_t &t) {
  static const int8_t FROM[] = {-1, 0, 1};
  static const uint8_t PART[] = {27, 16, 5};
  i = n / 3 * 2 + FROM[n % 3];
  t = PART[n % 3];
}

static void stretchRow(const uint16_t *in, uint32_t *out) {
  for (int x = 0; x < OUT; x++) {
    int i;
    uint32_t t;
    source(x, i, t);
    out[x] = blend(spread(in[max(i, 0)]), spread(in[min(i + 1, IN - 1)]), t);
  }
}

void show() {
  const uint16_t *image = (const uint16_t *)ui::lcd.getPointer();
  uint16_t *band = panel::band();
  if (!image || !band) return;
  int dx, dy;
  shift(dx, dy);

  static uint32_t rows[2][OUT];
  int have[2] = {-1, -1};  // which input rows are in rows[]
  for (int y0 = 0; y0 < ROWS; y0 += panel::BAND) {
    memset(band, 0, panel::WIDTH * panel::BAND * 2);
    for (int r = 0; r < panel::BAND; r++) {
      int y = y0 + r - dy;
      if (y < 0 || y >= OUT) continue;
      int i;
      uint32_t t;
      source(y, i, t);
      int a = max(i, 0), b = min(i + 1, IN - 1);
      for (int k : {a, b})
        if (have[k & 1] != k) {
          stretchRow(image + k * IN, rows[k & 1]);
          have[k & 1] = k;
        }
      const uint32_t *ra = rows[a & 1], *rb = rows[b & 1];
      uint16_t *out = band + r * panel::WIDTH + dx;
      for (int x = 0; x < OUT; x++) {
        uint32_t c = blend(ra[x], rb[x], t);
        uint16_t p = c | c >> 16;
        out[x] = p >> 8 | p << 8;
      }
    }
    panel::sendBand(TOP + y0);
  }
}

void backlight(uint8_t level) { panel::brightness(level); }

// ---------------------------------------------------------------- touch
// The touch chip pulls its interrupt line low while a finger is on the glass. That is all a tap needs.
static volatile uint32_t lastTouch = 0;
static volatile bool newTouch = false;

static void IRAM_ATTR onTouch() {
  uint32_t t = millis();
  if (t - lastTouch > 300) newTouch = true;
  lastTouch = t;
}

bool tapped() {
  if (!newTouch) return false;
  newTouch = false;
  return true;
}

// ---------------------------------------------------------------- start
static int readRegister(uint8_t chip, uint8_t reg) {
  Wire.beginTransmission(chip);
  Wire.write(reg);
  if (Wire.endTransmission() != 0 || Wire.requestFrom(chip, (uint8_t)1) != 1) return -1;
  return Wire.read();
}

static void writeRegister(uint8_t chip, uint8_t reg, uint8_t value) {
  Wire.beginTransmission(chip);
  Wire.write(reg);
  Wire.write(value);
  Wire.endTransmission();
}

// The reset lines of the display and the touch chip are not on the ESP32 but on pins 0 … 2 of a port
// expander (TCA9554). The manufacturer's examples start with this reset too.
static void resetDisplay() {
  static const uint8_t EXPANDER = 0x20, OUTPUTS = 1, DIRECTION = 3, LINES = 0x07;
  int out = readRegister(EXPANDER, OUTPUTS), dir = readRegister(EXPANDER, DIRECTION);
  if (out < 0 || dir < 0) {
    Serial.println("board: no port expander");
    return;
  }
  writeRegister(EXPANDER, OUTPUTS, out & ~LINES);
  writeRegister(EXPANDER, DIRECTION, dir & ~LINES);  // 0 = output
  delay(20);
  writeRegister(EXPANDER, OUTPUTS, out | LINES);
  delay(300);  // until the touch chip answers
}

void begin() {
  Wire.begin(PIN_SDA, PIN_SCL);
  resetDisplay();
  Wire.beginTransmission(TOUCH_V1);
  bool v1 = Wire.endTransmission() == 0;
  Serial.printf("board: version %d\n", v1 ? 1 : 2);

  if (!ui::lcd.createSprite(IN, IN)) Serial.println("board: no memory for the picture");
  ui::lcd.fillScreen(TFT_BLACK);
  if (!panel::begin(v1 ? 0 : 16)) Serial.println("board: the display doesn't start");

  pinMode(PIN_TOUCH_INT, INPUT_PULLUP);
  attachInterrupt(PIN_TOUCH_INT, onTouch, FALLING);
}

}  // namespace board
