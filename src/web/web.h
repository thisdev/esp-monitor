#pragma once
#include <Arduino.h>

void webBegin(bool safeMode);
void webLoop();

// in main.cpp
void requestWeather();
void requestHa();
void scheduleReboot(uint32_t delayMs);
extern bool safeMode;
extern bool apMode;
