# Architecture

```
src/
  main.cpp          start-up, Wi-Fi, scheduling of data fetches, safe mode
  core/             settings (config.*), build-time defaults
  boards/           one folder per device: display, backlight, touch (board.h = the interface)
  platform/         what differs between ESP8266 and ESP32 (platform.h), compatibility headers
  i18n/             translations of the display texts (strings.h = English master list)
  net/              TLS trust anchors, a buffered stream for fast JSON parsing
  sources/          data providers: weather, Home Assistant, markets, photos, sun times
  ui/               drawing toolkit (gfx.*), icons, fonts, the screen manager (display.*)
  screens/          built-in screens, one file each, and the registry of all screens (registry.cpp)
  widgets/          widgets: one folder each, registered at start-up (widget.h = the widget API)
  web/              web server and JSON API
  bootstrap/        the small installer (separate build, see docs/flashing.md)
web/                web interface (index.html) and its translations (i18n/*.json)
include/fonts/      generated font data (tools/mkfonts.py)
scripts/            build helpers, OTA upload, translation check, release check
```

## Boards and chips

The build picks one folder from `boards/` and one from `platform/` (`build_src_filter` in
`platformio.ini`); everything else is shared. All screens draw through `ui::lcd`. On the
SmallTV-Ultra that is the display itself. Boards with `FRAME_BUFFER=1` get the picture in memory and
bring it to their display in `board::show()`, which the screen manager calls after every drawing.

Screens work in layout units: the picture is always 240 units wide (`W`) and at least 240 high (`H`).
On a finer display (`SCREEN_W` × `SCREEN_H` pixels) the `Canvas` in `ui/canvas.h` turns the units into
pixels while drawing, and the fonts exist in that size, so everything is as sharp as the display.

The shared code uses the names of the ESP8266 Arduino core. On the ESP32, `platform/esp32/compat/`
provides them on top of its own libraries, so screens and widgets need no `#ifdef`. How to add a
device: [porting.md](porting.md).

## Screens and widgets

All screens are `Screen` entries (screens/screens.h): a key, defaults, a draw function and
optional hooks. The list has two parts:

- **Built-in screens** (`src/screens/`, listed in `registry.cpp`) have fixed ids (`SCR_HOME`,
  `SCR_BIGCLOCK` …) that the firmware uses directly, and their texts in `src/i18n/strings.h`.
- **Widgets** (`src/widgets/<name>/`) register themselves with `REGISTER_WIDGET` during the
  static initialisation, before `setup()`, and carry their own translations. The registry sorts
  them by key on first use, so the order doesn't depend on the link order. `/api/meta` lists
  every screen; for widgets it also sends the translations of name and description, which the
  web page adds to its dictionaries.

Widgets can declare settings (`WidgetField`). `widgets/settings.cpp` keeps their values in
`cfg.widgetData`, `/api/meta` describes the fields and the web page builds the inputs from that. A
widget's `loop` hook runs in the main loop while the widget is enabled or on screen.

Everything else (rotation, settings, API, web interface) goes through `screenCount()`,
`screenAt()` and `screenByKey()`. See [writing-a-widget.md](writing-a-widget.md).

## How a frame is drawn

`displayLoop()` (ui/display.cpp) runs in the main loop. It decides which screen is shown,
handles night mode and brightness, and once a second calls the screen's `draw(full)`:

- `full == true`: the screen was just switched to; draw everything on a black background.
- `full == false`: called every second; redraw only what changed (for example the minute, or
  `ha.version` / `mkVersion` counting up after new data arrived).

Screens draw through `tft`, which points at the display, or at an off-screen strip while a
screenshot is taken (`ui::capturing()`). For a screenshot the screen is drawn 15 times into a
240×16 strip (once with `FRAME_BUFFER=1`), so drawing must be repeatable: do not change state while `capturing()` is true.

The home screen composes itself off-screen in strips too, so that text and shapes can blend with
the gradient below them (`StripCanvas` can be read back).

## Data sources

Sources fetch in the main loop and store their results in plain structs (`wx`, `ha`, `mk[]`).
Screens only read those structs. A fetch blocks for up to a few seconds; the clock keeps running
because the fetches are spread out (markets: one quote per loop pass).

HTTPS requests run inside a `TlsGuard` (net/tls_guard.h): checking a certificate chain with
P-384 signatures takes BearSSL a few seconds of uninterrupted work, longer than the software
watchdog allows. The guard turns that watchdog off for the request; the hardware watchdog (~8 s)
stays on. `/api/status` reports the slowest guarded request as `tls_ms`. The CPU runs at
160 MHz for the same reason.

## Memory rules (ESP8266)

The ESP8266 has about 80 KB of RAM. TLS needs most of it.

- **Keep at least ~25 KB of heap free when idle**, or HTTPS requests fail. `/api/status` shows
  `heap`. Check it after every change.
- BearSSL's 16.7 KB receive buffer lives in the second heap in IRAM (build flag
  `MMU_CACHE16_IRAM48_SECHEAP_SHARED`). Don't put other large data there.
- Put constant data in flash (`PROGMEM`, `F("…")`). String literals in plain arrays end up in RAM.
- Allocation failure in `new` aborts (no exception). Use `malloc` and check for `nullptr` for
  large buffers.
- Fonts are loaded per draw and released by the screen manager afterwards; their glyph tables
  take several KB of heap.
- Large objects (`Config`, parse results) go on the heap, not the 4 KB loop stack.

## Settings

`Config cfg` (core/config.h) is stored as JSON in the EEPROM sector. Unknown keys are ignored and
missing keys get their default, so adding a setting needs no migration: add the field, its
default in `configDefaults()`, and read/write it in `configToJson()` / `configFromJson()`.
Screen settings are stored per screen key, so screens and widgets can be added, removed or
reordered freely.

## Languages

Display texts: `T(S_ID)` returns the text in the current language (see
[translating.md](translating.md)). Web interface: English text is the key, `web/i18n/<code>.json`
holds the translations; `scripts/embed_web.py` packs page and dictionaries into the firmware.
