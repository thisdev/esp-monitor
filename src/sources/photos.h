// Photo storage on the flash file system (LittleFS), folder /photos.
// Each photo is a raw 240×240 RGB565 image, high byte first (PHOTO_BYTES).
#pragma once
#include <Arduino.h>

static const size_t PHOTO_BYTES = 240 * 240 * 2;

extern bool fsOk;          // file system mounted
int photoCount();
String photoPath(int index);  // "/photos/<name>.rgb", empty if out of range
