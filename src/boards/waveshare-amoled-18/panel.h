// AMOLED panel 368×448 over QSPI: CO5300 (board version 2) or SH8601 (version 1). Both take the
// same commands; the picture of the CO5300 starts 16 columns further right.
#pragma once
#include <stdint.h>

namespace panel {

static const int WIDTH = 368, HEIGHT = 448;
static const int BAND = 16;  // rows per transfer

bool begin(int columnOffset);
void brightness(uint8_t level);
// Buffer for WIDTH × BAND pixels, RGB565 with the high byte first
uint16_t *band();
// Sends the buffer to the rows y … y + BAND - 1. y must be even.
void sendBand(int y);

}  // namespace panel
