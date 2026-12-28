// Display control: screen rotation, brightness and night mode, notifications, screenshots.
#pragma once
#include <Arduino.h>

#include "screens/screens.h"
#include "ui/canvas.h"

void displayInit();
// Full-screen status message (boot, Wi-Fi, safe mode)
void displayMessage(const char *title, const char *line1, const char *line2 = nullptr);

// Main loop: rotation, night mode, once per second the current screen
void displayLoop();

void displayShow(ScreenId id);  // show now; stays for its configured time
void displayRefresh();          // redraw the current screen (e.g. new weather data)
void displaySettingsChanged();  // redraw, or move on if the current screen was switched off
ScreenId displayCurrent();
bool displayUses(ScreenId id);  // on screen now, or part of the rotation (not while only the night clock shows)

void displayNotify(const String &text, uint16_t seconds, uint32_t rgb);

// Temporarily (10 s) override the brightness, e.g. while moving the slider in the web interface
void displayPreviewBrightness(uint8_t level);
uint8_t displayBrightness();
bool displayIsNight();

// Screenshot of the current screen as a 24-bit BMP (SCREEN_W × SCREEN_H), passed to sink in pieces.
// false if there is not enough memory (nothing was sent then).
static const uint32_t DISPLAY_BMP_SIZE = 54 + SCREEN_W * SCREEN_H * 3;
bool displayCapture(void (*sink)(const uint8_t *data, size_t len, void *ctx), void *ctx);
