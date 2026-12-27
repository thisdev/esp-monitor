# esp-monitor

Open firmware for small desk displays:

<img src="docs/images/devices.jpg" alt="SmallTV-Ultra with the mining watcher next to the Waveshare AMOLED board with the balcony solar widget" width="700">

| Device | Chip, display | Status |
|---|---|---|
| [GeekMagic SmallTV-Ultra](docs/devices/smalltv-ultra.md) | ESP8266, 240×240 IPS | supported |
| [Waveshare ESP32-S3-Touch-AMOLED-1.8](docs/devices/waveshare-amoled-18.md) | ESP32-S3, 368×448 AMOLED, touch | testing |

Other devices are **not supported**, also not other GeekMagic models (SmallTV Pro, …): their hardware
is different. Details and what was tested: [docs/devices.md](docs/devices.md). Adding one:
[docs/porting.md](docs/porting.md).

> [!WARNING]
> **No warranty.** This is unofficial firmware, provided "as is" ([MIT license](LICENSE)).
> Installing it replaces the manufacturer's firmware and may leave the device unusable. You do
> this at your own risk; the authors are not liable for any damage. Not affiliated with GeekMagic
> or Waveshare.

## Why

The manufacturer's firmware is closed: many features and settings are missing, and nothing can
be added. esp-monitor is open and modular: anyone can add their own screens as
[widgets](#your-own-widgets) and share them with everyone.

It contacts no unknown servers: data stays local, and only what a feature really needs is
requested (see [Privacy](#privacy)).

## Screenshots

| Clock & weather | Single quote | 24 hours |
|---|---|---|
| ![Clock & weather](docs/images/home.png) | ![Single quote](docs/images/single-quote.png) | ![24 hours](docs/images/24-hours.png) |

| Word clock | Forecast | Widget "Progress" |
|---|---|---|
| ![Word clock](docs/images/word-clock.png) | ![Forecast](docs/images/forecast.png) | ![Widget "Progress"](docs/images/widget-progress.png) |

| [Mining watcher](#mining-watcher): one miner | several miners | [Balcony solar](#balcony-solar) |
|---|---|---|
| ![One miner](docs/images/widget-mining.png) | ![Several miners](docs/images/widget-mining-overview.png) | ![Balcony solar](docs/images/widget-balcony-solar.png) |

Web interface:

<img src="docs/images/web-interface.png" alt="Web interface" width="600">

## Features

- **Your own widgets:** add a screen as one folder, no other file changes ([how](#your-own-widgets))
- Home screen with date, time, weather, sunrise and sunset
- Weather: 5-day forecast, 24-hour chart, warnings ([Bright Sky](https://brightsky.dev) / DWD;
  Germany and neighbours)
- [Mining watcher](#mining-watcher): live values of your Bitaxe, NerdAxe and other AxeOS miners
- [Balcony solar](#balcony-solar): how many plug-in solar devices are in use in Germany
- Home Assistant values, stock and crypto quotes, clocks, photo album, notifications, night mode
- Touch, where the device has it: a tap shows the next screen
- Web interface with live preview, English and German

## Installation

Files in [Releases](../../releases) start with the name of the device. Only use the ones for yours.

**Waveshare ESP32-S3-Touch-AMOLED-1.8:** over USB with `waveshare-amoled-18-usb.bin`, step by step on
[its page](docs/devices/waveshare-amoled-18.md).

**GeekMagic SmallTV-Ultra:**

1. Download `smalltv-ultra-installer.bin` and `smalltv-ultra-firmware.bin`.
2. Open the update page of the stock firmware, `http://<device-ip>/update`, and upload
   the installer. (The stock firmware only accepts small images, hence two steps.)
3. The device restarts and shows the installer. It joins the Wi-Fi the stock firmware used, or
   opens the access point `esp-monitor-setup` (then use `http://192.168.4.1`).
4. Open the address shown on the display and upload the firmware.
5. Open `http://esp-monitor.local` (or the IP on the display), **set an admin password**, then
   location, screens and language.

Updates on every device: upload the new `…-firmware.bin` in the web interface (System → Firmware).
Details, safe mode and going back to the stock firmware: [docs/flashing.md](docs/flashing.md).

## Building

Requires [PlatformIO](https://platformio.org/).

```bash
cp include/secrets.example.h include/secrets.h   # optional: Wi-Fi and admin password
pio run                                          # firmware for the SmallTV-Ultra
pio run -e waveshare-amoled-18                   # firmware for the Waveshare board
pio run -e installer                             # installer
ESP_HOST=<device-ip> pio run -t upload           # install over Wi-Fi
```

`include/secrets.h` is compiled into your binaries and is ignored by git. Never publish it or
binaries built with it.

## Mining watcher

A widget for up to six miners with AxeOS or a firmware with the same API (Bitaxe, NerdAxe …). It
reads them directly in your network, without a cloud or an account.

- **Ring:** the hashrate of the last hour, one spoke per minute, at the place of the minute hand of
  a clock. White is now. The dark spokes behind are the expected hashrate; orange means below 80 %.
  The history is recorded by the clock and starts empty after a restart.
- **Light:** runs around the ring when the miner has new accepted shares.
- **Values:** hashrate, efficiency, shares, best difficulty (all-time and session), chip and voltage
  regulator temperature.
- **Colours:** the chip temperature turns orange 5° and red 15° above the target of the fan control
  (red at 70° at the latest). Shares turn orange if the pool rejects more than 2 %. After a block
  find the ring is gold.
- **Several miners:** an overview with the total, then each miner in turn.

Setup: web interface → Widgets → enter the IP addresses, then switch on "Mining watcher" under
Display. It is off by default and connects to nothing until an address is entered.

## Balcony solar

Shows the number of plug-in solar devices ("Balkonkraftwerke") in use in Germany, the new ones of
this month and this year, and a bar per month for the last twelve months. The current month is bright.

The numbers come from the official register, the Marktstammdatenregister of the Bundesnetzagentur
(licence [dl-de/by-2-0](https://www.govdata.de/dl-de/by-2-0)). The widget asks once a day.

Setup: switch it on under Display; it is off by default. Optional: up to two German postcodes or
municipalities under Widgets, each with its own row.

## Your own widgets

A widget is a folder in `src/widgets/`. It registers itself and brings its own translations;
no other file of the project changes. After building, it appears in the web interface under
Screens, with on/off switch, duration and "Show" button.

1. Copy the example widget:
   ```bash
   cp -r src/widgets/progress src/widgets/hello
   mv src/widgets/hello/progress.cpp src/widgets/hello/hello.cpp
   ```
2. Replace the content of `hello.cpp`:
   ```cpp
   #include "widgets/widget.h"
   using namespace ui;

   #define TEXTS_EN(X) X(NAME, "Hello") X(DESC, "Says hello") X(HELLO, "Hello, world")
   #define TEXTS_DE(X) X(NAME, "Hallo") X(DESC, "Sagt Hallo") X(HELLO, "Hallo, Welt")
   WIDGET_TEXTS(TEXTS_EN)
   WIDGET_TRANSLATION(de, TEXTS_DE)

   static void draw(bool full) {
     if (full) text(TX(HELLO), 120, 126, CENTER, L1, BG, F_T20);
   }

   REGISTER_WIDGET(.key = "hello", .defaultOn = false, .defaultSec = 10, .draw = draw);
   ```
3. Build and install: `pio run -t upload`.

Drawing functions, own settings and data sources, texts and memory rules:
[docs/writing-a-widget.md](docs/writing-a-widget.md).

**Add your widget to this repository:** fork, add your folder, open a pull request. It only
touches your folder, so it never conflicts with other contributions. Before that:
`pio run` without warnings, `python3 scripts/i18n_check.py` passes, tested on a device
([CONTRIBUTING.md](CONTRIBUTING.md)).

## Privacy

The device connects only to:

| Service | When | Sent |
|---|---|---|
| NTP (default `ptbtime1.ptb.de`) | always | time request |
| `api.brightsky.dev` | location set | coordinates, time zone |
| Home Assistant (your network) | if configured | your token |
| Miners (your network, widget "Mining watcher") | if configured | nothing |
| `www.marktstammdatenregister.de` (widget "Balcony solar") | widget switched on or shown | dates; if entered, postcode or municipality |
| `www.ls-tc.de`, `www.tradegatebsx.com`, `api.kraken.com` | quotes added | instrument ID |

HTTPS certificates are verified. No telemetry, no vendor cloud.

## Documentation

[Devices](docs/devices.md) · [Installing](docs/flashing.md) · [Architecture](docs/architecture.md) ·
[Writing a widget](docs/writing-a-widget.md) · [Translating](docs/translating.md) ·
[Adding a device](docs/porting.md) · [HTTP API](docs/api.md) · [Contributing](CONTRIBUTING.md) · [Security](SECURITY.md)

## License

[MIT](LICENSE): use, copy, change and share it freely, also commercially. Keep the license text
with its copyright notice, which names this repository. Third-party parts keep their licenses:
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
