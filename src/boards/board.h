// The interface between the shared code and a board: one folder per board in boards/, with a
// board.cpp that implements it (see docs/porting.md).
//
// The shared code draws a picture through ui::lcd. On a board with a 240×240 display that is the
// display itself. A board with FRAME_BUFFER=1 gets the picture in memory instead, with SCREEN_W ×
// SCREEN_H pixels, and brings it to its display in show().
#pragma once
#include <Arduino.h>

namespace board {

// Name of the folder and of the environment in platformio.ini, also in /api/status. It is the end of
// a mark in the firmware file (BOARD_MARK "name"): the web interface and scripts/ota-upload.sh look
// for the mark and refuse a file for another board.
extern const char *const ID;
#define BOARD_MARK "esp-monitor:board="
extern const char *const HOSTNAME;  // name in the network, different per board: both may run at home

void begin();                    // display on, picture black, backlight off
void backlight(uint8_t level);   // 0 (off) … 255
void show();                     // after every drawing
bool tapped();                   // true once per tap on the display or a button

}  // namespace board
