// Progress: how much of the day, week, month and year has passed.
//
// Example widget and template: copy this folder to src/widgets/<your-name>/, rename the file,
// change the key and the texts, and build. Nothing else in the project has to change.
// Guide: docs/writing-a-widget.md
#include "widgets/widget.h"

using namespace ui;

// ---------------------------------------------------------------- texts
// English first: it defines the ids and is the fallback. NAME and DESC must come first.
// clang-format off
#define TEXTS_EN(X) \
  X(NAME, "Progress") \
  X(DESC, "How much of the day, week, month and year has passed") \
  X(TITLE, "Progress") \
  X(DAY, "Day") \
  X(WEEK, "Week") \
  X(MONTH, "Month") \
  X(YEAR, "Year") \
  X(PERCENT, "%d%%")

#define TEXTS_DE(X) \
  X(NAME, "Fortschritt") \
  X(DESC, "Wie viel von Tag, Woche, Monat und Jahr vergangen ist") \
  X(TITLE, "Fortschritt") \
  X(DAY, "Tag") \
  X(WEEK, "Woche") \
  X(MONTH, "Monat") \
  X(YEAR, "Jahr") \
  X(PERCENT, "%d %%")
// clang-format on

WIDGET_TEXTS(TEXTS_EN)
WIDGET_TRANSLATION(de, TEXTS_DE)

// ---------------------------------------------------------------- layout
static const int Y0 = 44 + XH / 8;  // top of the first row (XH: extra height of some displays)
static const int RH = 46 + XH / 5;  // row height
static const int BAR_DY = 26, BAR_H = 8;

// ---------------------------------------------------------------- values
static bool leapYear(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

static int daysInMonth(const struct tm &t) {
  static const uint8_t D[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  return t.tm_mon == 1 && leapYear(t.tm_year + 1900) ? 29 : D[t.tm_mon];
}

// Fraction 0…1 of row i (0 day, 1 week, 2 month, 3 year)
static float fraction(int i) {
  float day = (now.tm_hour * 3600 + now.tm_min * 60 + now.tm_sec) / 86400.0f;
  switch (i) {
    case 0: return day;
    case 1: return ((now.tm_wday + 6) % 7 + day) / 7;  // weeks start on Monday
    case 2: return (now.tm_mday - 1 + day) / daysInMonth(now);
    default: return (now.tm_yday + day) / (leapYear(now.tm_year + 1900) ? 366 : 365);
  }
}

// ---------------------------------------------------------------- drawing
static void row(int i, bool full) {
  static const uint8_t LABEL[] = {W_DAY, W_WEEK, W_MONTH, W_YEAR};
  const uint16_t colour[] = {ACC, GREEN, ORANGE, INDIGO};
  int y = Y0 + i * RH, x0 = PAD, x1 = W - PAD;
  float f = fraction(i);

  if (full) text(widgetText(widgetLangs_, LABEL[i]), x0, y + 16, LEFT, L1, BG, F_T16);
  char pct[16];
  snprintf(pct, sizeof(pct), TX(PERCENT), (int)(f * 100));
  tft.fillRect(x1 - 70, y, 70, 20, BG);  // clear the old value
  text(pct, x1, y + 16, RIGHT, L2, BG, F_T16);

  int by = y + BAR_DY, fill = max(BAR_H, (int)((x1 - x0) * f + 0.5f));
  tft.fillSmoothRoundRect(x0, by, x1 - x0, BAR_H, BAR_H / 2, CARD2, BG);
  tft.fillSmoothRoundRect(x0, by, fill, BAR_H, BAR_H / 2, colour[i], CARD2);
}

static void draw(bool full) {
  if (!full && !newMinute()) return;  // the bars move at most once per minute
  if (full) title(TX(TITLE));
  for (int i = 0; i < 4; i++) row(i, full);
}

static bool hasTime() { return timeValid; }

// ---------------------------------------------------------------- registration
REGISTER_WIDGET(.key = "progress", .defaultOn = false, .defaultSec = 10, .draw = draw, .available = hasTime);
