// Photo storage on the flash file system (LittleFS), folder /photos.
// Each photo is a raw RGB565 image, high byte first, in the size of the picture (SCREEN_W × SCREEN_H).
#pragma once
#include <Arduino.h>

#include "ui/canvas.h"

static const size_t PHOTO_BYTES = SCREEN_W * SCREEN_H * 2;

extern bool fsOk;          // file system mounted
int photoCount();
String photoPath(int index);  // "/photos/<name>.rgb", empty if out of range
