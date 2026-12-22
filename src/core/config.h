// Settings. They are stored as JSON in the emulated EEPROM, so adding or removing a field keeps
// all other settings. To add one: a field here, a default in configDefaults(), and the JSON key
// in configToJson() / configFromJson() (config.cpp), then the input in web/index.html.
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

#define FW_VERSION "0.5.0"

#define MAX_SCREENS 32  // built-in screens + widgets (screens/registry.cpp, src/widgets/)

struct ScreenCfg {
  bool en;
  uint16_t sec;
};

#define WIDGET_DATA 320  // bytes for the settings of all widgets together (widgets/settings.cpp)

#define HA_TILES 6

struct HaTile {
  char entity[64];  // e.g. sensor.living_room_temperature
  char label[24];   // empty = name from Home Assistant
};

#define MK_MAX 6

enum MkSource : uint8_t { MK_NONE, MK_LS, MK_TG, MK_KRAKEN };

struct MkInst {
  uint8_t src;    // MkSource
  char id[16];    // L&S: instrument id, Tradegate: ISIN, Kraken: pair (e.g. XBTEUR)
  char name[24];  // display name
};

struct Config {
  // Language of the display, the web interface and API messages (see src/i18n)
  char lang[6];

  // Location and weather
  char locName[40];
  float lat, lon;
  bool hasLoc;
  uint16_t weatherMin;
  bool alerts;

  // Time
  char tzPosix[48];
  char tzIana[40];
  char ntp[48];

  // Display
  ScreenCfg screens[MAX_SCREENS];
  uint32_t accent;  // 0xRRGGBB
  uint8_t brightness;
  bool nightEn;
  uint16_t nightStart, nightEnd;  // minutes after midnight
  uint8_t nightBrightness;
  bool nightClockOnly;

  // Home Assistant (local network only, http://)
  bool haEn;  // off: no connection, no values, screen skipped
  char haUrl[72];
  char haToken[256];
  uint16_t haPollSec;
  char haTitle[24];
  bool haOnHome;  // first two values on the home screen
  HaTile haTiles[HA_TILES];

  // Markets
  MkInst mk[MK_MAX];
  uint16_t mkPollSec;
  int8_t mkFocus;  // single view: index, or -1 = all in turn

  // Widgets: values of the fields they declare (WidgetField in screens/screens.h)
  uint8_t widgetData[WIDGET_DATA];

  // System (empty = values from include/secrets.h)
  char wifiSsid[33];
  char wifiPass[65];
  char adminPass[33];
};

extern Config cfg;

void configDefaults();
bool configLoad();
bool configSave();
// Never contains passwords or the Home Assistant token, only whether they are set.
void configToJson(JsonDocument &doc);
// Applies the fields that are present. On invalid values: false, an error text, no change.
bool configFromJson(JsonVariantConst in, String &err, bool &needsReboot);

const char *adminPassword();
bool haConfigured();  // switched on, with address, token and at least one entity
bool mkConfigured();  // at least one quote
