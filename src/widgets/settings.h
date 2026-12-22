// Settings of widgets. A widget declares its fields (WidgetField in screens/screens.h) and reads
// them with settingText() / settingNumber(); storing them, the web interface and the API need no
// further code. The values live in cfg.widgetData, in the order of the registry.
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

#include "core/config.h"
#include "screens/screens.h"

const char *settingText(const WidgetField &field, uint8_t index = 0);
int settingNumber(const WidgetField &field);  // switch: 0 or 1

// For core/config.cpp and web/web.cpp
void widgetDefaults();
void widgetsToJson(JsonObject out);
bool widgetsFromJson(JsonVariantConst in, String &err);
void widgetsNotify(const Config &before);  // calls changed() of widgets whose settings differ
