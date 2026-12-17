// Registry of all screens: the built-in ones listed below, then the widgets from src/widgets/,
// which register themselves (see widgets/widget.h and docs/writing-a-widget.md).
//
// A built-in screen needs an id in screens.h and a line here, in the same position as the id.
// New features should be widgets instead: they need no change in this file.
#include "screens/screens.h"

#include "core/config.h"
#include "sources/ha.h"
#include "sources/markets.h"
#include "sources/weather.h"

static bool hasForecast() { return wx.valid && wx.nDays > 0; }

// clang-format off
static const Screen BUILTIN[SCR_BUILTIN_COUNT] = {
  // key        name              description                                          on     sec  draw          available       enter        cycles
  {"home",     "Clock & weather", "Weather widget with date, time, sunrise and sunset", true,  30, homeDraw,     nullptr,        nullptr,     nullptr},
  {"forecast", "Forecast",        "5 days with high, low and rain",                     true,  12, forecastDraw, hasForecast,    nullptr,     nullptr},
  {"hourly",   "24 hours",        "Temperature curve, chance of rain, rain summary",    true,  12, hourlyDraw,   hasForecast,    nullptr,     nullptr},
  {"ha",       "Home Assistant",  "Up to 6 values as tiles",                            false, 15, haDraw,       haConfigured,   nullptr,     nullptr},
  {"markets",  "Markets",         "List with chart and daily change",                   false, 15, marketsDraw,  mkConfigured,   nullptr,     nullptr},
  {"ticker",   "Single quote",    "One quote large with chart, high and low",           false, 15, tickerDraw,   mkConfigured,   tickerEnter, tickerCycles},
  {"analog",   "Analogue clock",  "Classic clock face",                                 false, 15, analogDraw,   nullptr,        nullptr,     nullptr},
  {"big",      "Large clock",     "Large digits",                                       false, 15, bigClockDraw, nullptr,        nullptr,     nullptr},
  {"words",    "Word clock",      "“It is quarter past ten”",                           false, 15, wordsDraw,    nullptr,        nullptr,     nullptr},
  {"photo",    "Photo album",     "Your pictures with the time",                        false, 10, photoDraw,    photoAvailable, nullptr,     photoCycles},
  {"system",   "System",          "IP address, Wi-Fi, memory",                          false,  8, systemDraw,   nullptr,        nullptr,     nullptr},
};
// clang-format on

// Widgets register during the static initialisation, before setup(); the order between files
// is undefined there, so the list is sorted by key on first use.
static const uint8_t MAX_WIDGETS = MAX_SCREENS - SCR_BUILTIN_COUNT;
static const Screen *widgets[MAX_WIDGETS];  // zero-initialised before any constructor runs
static uint8_t widgetCount = 0;
static bool sorted = false;

static bool keyTaken(const char *key) {
  for (const Screen &s : BUILTIN)
    if (!strcmp(s.key, key)) return true;
  for (uint8_t i = 0; i < widgetCount; i++)
    if (!strcmp(widgets[i]->key, key)) return true;
  return false;
}

bool registerScreen(const Screen *s) {
  if (!s || !s->key || !s->draw || keyTaken(s->key) || widgetCount >= MAX_WIDGETS) return false;
  widgets[widgetCount++] = s;
  sorted = false;
  return true;
}

static void sortWidgets() {
  if (sorted) return;
  for (uint8_t i = 1; i < widgetCount; i++)  // insertion sort: a handful of entries
    for (uint8_t j = i; j > 0 && strcmp(widgets[j - 1]->key, widgets[j]->key) > 0; j--) {
      const Screen *t = widgets[j];
      widgets[j] = widgets[j - 1];
      widgets[j - 1] = t;
    }
  sorted = true;
}

uint8_t screenCount() { return SCR_BUILTIN_COUNT + widgetCount; }

const Screen &screenAt(ScreenId id) {
  if (id < SCR_BUILTIN_COUNT) return BUILTIN[id];
  sortWidgets();
  id -= SCR_BUILTIN_COUNT;
  return id < widgetCount ? *widgets[id] : BUILTIN[SCR_HOME];
}

int screenByKey(const char *key) {
  if (!key) return -1;
  for (uint8_t i = 0; i < screenCount(); i++)
    if (!strcmp(screenAt(i).key, key)) return i;
  return -1;
}
