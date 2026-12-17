// Weather data model, filled by a provider.
//
// The built-in provider is the German Weather Service (DWD) via Bright Sky (api.brightsky.dev,
// hosted in Germany, covers Germany and its surroundings). Only the coordinates and the time
// zone are sent. Another provider only has to implement weatherFetch() and fill `wx`.
#pragma once
#include <Arduino.h>

enum WxIcon : uint8_t {
  WX_UNKNOWN,
  WX_CLEAR_DAY,
  WX_CLEAR_NIGHT,
  WX_PARTLY_DAY,
  WX_PARTLY_NIGHT,
  WX_CLOUDY,
  WX_FOG,
  WX_WIND,
  WX_RAIN,
  WX_SLEET,
  WX_SNOW,
  WX_HAIL,
  WX_THUNDER,
};

struct WxHour {
  uint8_t day, month, hour, wday;
  int16_t t10;   // temperature × 10 (°C)
  uint8_t pop;   // chance of precipitation %, 255 = unknown
  uint16_t p10;  // precipitation mm × 10
  uint8_t icon;
  uint8_t wind;  // km/h
};

struct WxDay {
  uint8_t day, month, wday;
  int16_t tmin10, tmax10;
  uint8_t pop;   // highest chance of precipitation %
  uint16_t p10;  // total precipitation
  uint8_t icon;
};

struct WxAlert {
  uint8_t severity;  // 1 minor, 2 moderate, 3 severe, 4 extreme
  char event[32];
  char headline[72];
  char expires[16];  // e.g. "Fri 18:00"
};

struct WxCurrent {
  bool valid;
  int16_t t10;
  uint8_t icon;
  char condition[16];
  uint8_t humidity;
  uint16_t wind10, gust10;
  uint16_t pressure10;
  char time[6];
};

static const uint8_t WX_MAX_HOURS = 132;
static const uint8_t WX_MAX_DAYS = 6;
static const uint8_t WX_MAX_ALERTS = 3;

struct Weather {
  bool valid;  // forecast available
  WxCurrent cur;
  WxHour hours[WX_MAX_HOURS];
  uint8_t nHours;
  WxDay days[WX_MAX_DAYS];
  uint8_t nDays;
  WxAlert alerts[WX_MAX_ALERTS];
  uint8_t nAlerts;
  char stationName[40];  // place name of the warning area
  time_t updated;        // last successful fetch
  char lastError[64];
};

extern Weather wx;
extern uint32_t tlsStackMax;  // highest measured BearSSL stack use

bool weatherFetch();  // blocks for a few seconds (3 HTTPS requests); true on success
void weatherClear();
const char *wxIconName(uint8_t icon);       // "clear-day" …
const char *wxConditionText(uint8_t icon);  // "Sunny" …, in the current language
