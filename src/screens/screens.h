// The screens the display rotates through.
//
// A screen is a draw function plus a few optional hooks. The display calls draw(true) once when
// the screen appears (on a black screen) and draw(false) once per second afterwards; redraw only
// what changed in that case.
//
// Two kinds share this list:
//   * built-in screens (src/screens/, listed in screens/registry.cpp), and
//   * widgets (src/widgets/<name>/), which register themselves at start-up and need no change
//     anywhere else. New screens should be widgets: see docs/writing-a-widget.md.
#pragma once
#include <Arduino.h>

struct WidgetLang;

// Index into the list of screens: the built-in screens first (in this order), then the widgets
// sorted by key. Only the built-in ids are fixed; find a widget with screenByKey().
typedef uint8_t ScreenId;
enum : uint8_t {
  SCR_HOME,      // weather widget: date, time, sunrise and sunset
  SCR_FORECAST,  // 5-day forecast
  SCR_HOURLY,    // next 24 hours as a chart
  SCR_HA,        // Home Assistant tiles
  SCR_MARKETS,   // list of quotes
  SCR_TICKER,    // one quote with a 24 h chart
  SCR_ANALOG,    // analogue clock
  SCR_BIGCLOCK,  // large digits (also the night clock)
  SCR_WORDS,     // word clock
  SCR_PHOTO,     // photo album
  SCR_SYSTEM,    // system information
  SCR_BUILTIN_COUNT
};

// One setting of a widget: shown in the web interface, stored with the other settings.
enum FieldType : uint8_t { FIELD_TEXT, FIELD_NUMBER, FIELD_SWITCH };
struct WidgetField {
  const char *key;      // name in the settings, never change it once released
  FieldType type;
  uint8_t label;        // text id (W_…)
  uint8_t hint;         // text id of a longer explanation, 0 = none
  uint8_t count;        // text: number of inputs, e.g. a list of addresses (0 = one)
  uint8_t size;         // text: buffer size of one input, including the final 0
  int16_t min, max;     // number: allowed range
  int16_t def;          // number, switch: default value (texts start empty)
  const char *unit;     // number: shown in the input, optional
  const char *example;  // text: placeholder, optional
  bool (*check)(char *value);  // text: optional, may tidy up the value; false = invalid
};

struct Screen {
  const char *key;   // id in settings and API, e.g. "home". Never change it once released.
  const char *name;  // English name for the web interface (translated there)
  const char *desc;  // English one-line description for the web interface
  bool defaultOn;
  uint16_t defaultSec;
  void (*draw)(bool full);
  bool (*available)();  // optional: false = skip in the rotation (e.g. no data yet)
  void (*enter)();      // optional: called before the screen is shown again (rotation or "Show")
  bool (*cycles)();     // optional: true = shows another item each time, so redraw it even
                        // when it is the only enabled screen
  // Widgets only
  void (*loop)();     // optional: called from the main loop while Wi-Fi is up and the widget is in
                      // use (enabled or on screen); fetch data here
  void (*changed)();  // optional: its settings were changed
  const WidgetField *fields;  // optional: its settings
  uint8_t fieldCount;
  WidgetLang *const *texts;  // their translations (set by REGISTER_WIDGET)
};

uint8_t screenCount();                // built-in screens + widgets
const Screen &screenAt(ScreenId id);  // id < screenCount()
int screenByKey(const char *key);     // -1 if unknown

// Called by REGISTER_WIDGET (widgets/widget.h) during start-up. false if the key is taken or
// there is no room left (see MAX_SCREENS in core/config.h).
bool registerScreen(const Screen *s);

// Draw functions, one file each in src/screens/
void homeDraw(bool full);
void forecastDraw(bool full);
void hourlyDraw(bool full);
void haDraw(bool full);
void marketsDraw(bool full);
void tickerDraw(bool full);
void tickerEnter();
bool tickerCycles();
void analogDraw(bool full);
void bigClockDraw(bool full);
void wordsDraw(bool full);
void photoDraw(bool full);
bool photoAvailable();
bool photoCycles();
void systemDraw(bool full);

// Home screen preview for screenshots: another time of day (minutes) or weather icon, -1 = real
void homeSimulate(int minute, int icon);
uint32_t homeRenderMs();  // duration of the last full home screen render
