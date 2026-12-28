// Waveshare ESP32-S3-Touch-AMOLED-1.8: ESP32-S3, 16 MB flash, 8 MB PSRAM, AMOLED 368×448, touch
//
// The picture has 360×438 pixels: a layout unit is 1.5 pixels. The rest is room to move it.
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

static_assert(panel::HEIGHT % panel::BAND == 0, "whole bands");

// ---------------------------------------------------------------- picture
// A still picture burns into an AMOLED. So it moves by a pixel every few minutes, within the margin
// that the display has around it.
static const int ROOM_X = panel::WIDTH - SCREEN_W, ROOM_Y = panel::HEIGHT - SCREEN_H;  // 8, 10

static int swing(uint32_t step, int room) {  // 0 … room and back
  int a = step % (2 * room);
  return a < room ? a : 2 * room - a;
}

void show() {
  const uint16_t *image = ui::lcd.pixels();
  uint16_t *band = panel::band();
  if (!image || !band) return;
  uint32_t step = millis() / 180000;
  int dx = swing(step + ROOM_X / 2, ROOM_X), dy = swing(step / 3 + ROOM_Y / 2, ROOM_Y);  // starts in the middle

  for (int y0 = 0; y0 < panel::HEIGHT; y0 += panel::BAND) {
    memset(band, 0, panel::WIDTH * panel::BAND * 2);
    for (int r = 0; r < panel::BAND; r++) {
      int y = y0 + r - dy;
      if (y >= 0 && y < SCREEN_H) memcpy(band + r * panel::WIDTH + dx, image + y * SCREEN_W, SCREEN_W * 2);
    }
    panel::sendBand(y0);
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

  if (!ui::lcd.begin()) Serial.println("board: no memory for the picture");
  ui::lcd.fillScreen(TFT_BLACK);
  if (!panel::begin(v1 ? 0 : 16)) Serial.println("board: the display doesn't start");

  pinMode(PIN_TOUCH_INT, INPUT_PULLUP);
  attachInterrupt(PIN_TOUCH_INT, onTouch, FALLING);
}

}  // namespace board
