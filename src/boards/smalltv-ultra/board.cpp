// GeekMagic SmallTV-Ultra: ESP8266, ST7789 240×240 over SPI, no touch, no button
#include "boards/board.h"

#include "ui/gfx.h"

namespace board {

static const char MARK[] = BOARD_MARK "smalltv-ultra";
const char *const ID = MARK + sizeof(BOARD_MARK) - 1;
const char *const HOSTNAME = "esp-monitor";

void backlight(uint8_t level) { analogWrite(PIN_BACKLIGHT, 255 - level); }  // active low

void begin() {
  pinMode(PIN_BACKLIGHT, OUTPUT);
  analogWriteRange(255);
  analogWriteFreq(1000);
  backlight(0);
  ui::lcd.init();
  ui::lcd.setRotation(0);
  ui::lcd.fillScreen(TFT_BLACK);
}

void show() {}
bool tapped() { return false; }

}  // namespace board
