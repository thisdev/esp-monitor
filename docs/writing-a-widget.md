# Writing a widget

A widget is a screen in its own folder, `src/widgets/<name>/`. It registers itself when the
firmware starts, brings its own translations and needs **no change in any other file**: add the
folder, build, and it appears in the web interface (Screens) with its switch, duration and a
"Show" button.

The firmware ships one widget as a template: [`src/widgets/progress/`](../src/widgets/progress/)
shows how much of the day, week, month and year has passed.

## 1. Create the folder

Copy the template and rename it:

```bash
cp -r src/widgets/progress src/widgets/dayofyear
mv src/widgets/dayofyear/progress.cpp src/widgets/dayofyear/dayofyear.cpp
```

## 2. Write the widget

`src/widgets/dayofyear/dayofyear.cpp`:

```cpp
// Day of the year: a large number and a bar through the year.
#include "widgets/widget.h"

using namespace ui;

// Texts. English first: it defines the ids and is the fallback for every language.
// NAME and DESC must come first: name and description in the web interface.
#define TEXTS_EN(X) \
  X(NAME, "Day of the year") \
  X(DESC, "Day number and progress through the year") \
  X(TITLE, "Day of the year")
#define TEXTS_DE(X) \
  X(NAME, "Tag im Jahr") \
  X(DESC, "Nummer des Tages und Fortschritt im Jahr") \
  X(TITLE, "Tag im Jahr")

WIDGET_TEXTS(TEXTS_EN)
WIDGET_TRANSLATION(de, TEXTS_DE)

static void draw(bool full) {
  if (!full && !newDay()) return;  // called every second: redraw only when needed
  if (full) title(TX(TITLE));      // translated text, top left
  int day = now.tm_yday + 1;
  tft.fillRect(0, 100, W, 60, BG);
  text(String(day), 120, 150, CENTER, L1, BG, F_NUM_L);
  card(PAD, 196, W - 2 * PAD, 8, 4, CARD2);
  card(PAD, 196, (W - 2 * PAD) * day / 365, 8, 4, ACC);
}

static bool hasTime() { return timeValid; }

REGISTER_WIDGET(.key = "dayofyear", .defaultOn = false, .defaultSec = 10, .draw = draw,
                .available = hasTime);
```

## 3. Build and look at it

```bash
pio run -t upload
curl -u admin:PASSWORD -X POST 'http://esp-monitor.local/api/screen?id=dayofyear'
curl -u admin:PASSWORD -o shot.bmp http://esp-monitor.local/api/screenshot
```

Look at `shot.bmp`, and at the real display for the edges. Check `heap` in `/api/status`.

## Reference

### Registration

`REGISTER_WIDGET(...)` takes the fields of `struct Screen` (`src/screens/screens.h`) by name, in
this order:

| field | |
|---|---|
| `.key` | id in the settings and the API: lower-case letters, digits, `_`. Unique; never change it once released, the settings are stored under it |
| `.defaultOn` | enabled after a fresh install |
| `.defaultSec` | seconds on screen |
| `.draw` | `void draw(bool full)`, see below |
| `.available` | optional `bool f()`: false skips the widget in the rotation (no data yet) |
| `.enter` | optional `void f()`: called before the widget is shown again (by the rotation or the "Show" button) |
| `.cycles` | optional `bool f()`: true if it shows something new each time, so it is redrawn even when it is the only enabled screen |

Widgets come after the built-in screens in the rotation, sorted by key. A key that is already
taken is ignored at start-up; up to 32 screens fit (`MAX_SCREENS` in `core/config.h`).

### Drawing

The display calls `draw(true)` once when the widget appears, on a black screen, and
`draw(false)` once per second afterwards.

- With `full == true` draw everything.
- With `full == false` return quickly if nothing changed; otherwise clear and redraw only the
  parts that changed (the display cannot be read back, so paint over the old content with `BG`).
- Keep text inside the safe area: `SAFE_L` = 10 … `SAFE_R` = 230, `SAFE_T` = 10 …
  `SAFE_B` = 228. The case covers the outer pixels.
- If the widget keeps state between draws, don't change it while `capturing()` is true: a
  screenshot calls `draw(true)` 15 times, once per strip.

What `widgets/widget.h` gives you (from `ui/gfx.h`):

| | |
|---|---|
| `tft` | the drawing target (TFT_eSPI API: `fillRect`, `drawWideLine`, `fillSmoothCircle`, `fillSmoothRoundRect` …) |
| `text(s, x, y, align, colour, bg, font)` | anti-aliased text, `y` is the baseline; returns the width |
| `fit`, `wrap`, `width` | shorten with "…", wrap to lines, measure |
| `title`, `caption`, `card` | screen title, small caption, rounded rectangle |
| `L1`, `L2`, `L3`, `CARD`, `CARD2`, `ACC`, `GREEN`, `RED` … | the colour palette (`ACC` = the user's accent colour) |
| `F_T11` … `F_T20`, `F_NUM_M`, `F_NUM_L`, `F_TEMP`, `F_TIME`, `F_CLOCK_XL` | fonts; the number fonts contain only digits and a few signs |
| `W`, `H`, `PAD`, `SAFE_L/T/R/B` | layout |
| `now`, `timeValid`, `newMinute()`, `newDay()` | current local time |
| `temp`, `hhmm`, `dateText`, `decimal`, `percent` | formatting in the current language |
| `drawIcon(icon, x, y, size)`, `ic…` | weather icons and small symbols |
| `T(S_…)` | the shared firmware texts (weekdays, months, weather conditions …) |
| `cfg` | the settings (`core/config.h`), e.g. `cfg.lat`, `cfg.lon`, `cfg.hasLoc` |

Data from the built-in sources can be read from their headers, e.g. `#include
"sources/weather.h"` (`wx`), `"sources/ha.h"` (`ha`), `"sources/markets.h"`.

### Texts

- `WIDGET_TEXTS(LIST)` defines the English texts and the ids; `TX(ID)` returns a text in the
  current language, English if it is missing.
- `WIDGET_TRANSLATION(code, LIST)` adds a language (`de`, `fr` …, as in
  `src/i18n/languages.cpp`). Entries may be missing; an id that English doesn't have is a
  compile error.
- `NAME` and `DESC` are shown in the web interface; the page gets their translations from
  `/api/meta`, so the widget needs no entry in `web/i18n/*.json`.
- Texts are stored in flash; `TX()` copies into a small RAM buffer that stays valid for the
  next 7 calls of `T()`/`TX()`. Use `snprintf(buf, n, TX(FORMAT), …)` for numbers.
- Keep `%d`, `%s` … in the same order in every language.

### Memory

RAM is very tight: about 26 KB are free while idle and a TLS connection needs most of it (see
[architecture.md](architecture.md#memory-rules-esp8266)).

- No large buffers: draw directly; strings up to a few dozen bytes on the stack are fine.
- No `static String` or growing containers; keep state in small fixed-size variables.
- Constant tables go to flash with `PROGMEM` (read with `pgm_read_…`).
- The widget's texts are already in flash.

### Settings and data of your own

A widget can't add fields to the web interface yet. Until then, use constants at the top of the
file, or read what the existing settings provide. If your widget needs its own data source (an
HTTP request), look at `src/sources/` and the rules in [CONTRIBUTING.md](../CONTRIBUTING.md):
no new outgoing connection without a setting that is off by default.

## Sharing a widget

- **Pull request:** a widget only adds its folder, so pull requests don't conflict with each
  other.
  1. Fork the repository on GitHub and clone your fork.
  2. `git checkout -b widget-<name>`, add `src/widgets/<name>/`, commit.
  3. Check: `pio run` builds without warnings, `python3 scripts/i18n_check.py` passes,
     `./scripts/release-check.sh` finds no secrets, the widget looks right on a real device
     (edges!) and `heap` in `/api/status` stays above ~25 KB.
  4. `git push` and open a pull request; a screenshot (`/api/screenshot?lang=en`) helps.
- **For yourself:** keep the folder in your fork; updates from upstream merge without conflicts
  because no shared file changes.
- **Removing one:** delete its folder. Its settings stay in the device's memory and are used
  again if the folder comes back.

## Built-in screens

The screens in `src/screens/` (home, forecast, clocks …) are part of the core: they have fixed
ids that the firmware uses (e.g. the night clock) and use the shared text list
`src/i18n/strings.h`. New features should be widgets.
