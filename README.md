# esp-monitor

Open firmware for the **GeekMagic SmallTV-Ultra**:

| | |
|---|---|
| Chip | ESP8266 (ESP-12F module, 4 MB flash) |
| Display | ST7789, 240×240 IPS, SPI |
| USB-C | power only, no USB-serial chip: installs run over Wi-Fi |

Other GeekMagic models (SmallTV Pro, …) use different hardware and are **not supported**.

> [!WARNING]
> **No warranty.** This is unofficial firmware, provided "as is" ([MIT license](LICENSE)).
> Installing it replaces the manufacturer's firmware and may leave the device unusable. You do
> this at your own risk; the authors are not liable for any damage. Not affiliated with GeekMagic.

## Why

The manufacturer's firmware is closed: many features and settings are missing, and nothing can
be added. esp-monitor is open and modular, so anyone can use the device their way and contribute.

It contacts no unknown servers: data stays local, and only what a feature really needs is
requested (see [Privacy](#privacy)).

## Features

- Home screen with date, time, weather, sunrise and sunset
- Weather: 5-day forecast, 24-hour chart, warnings ([Bright Sky](https://brightsky.dev) / DWD;
  Germany and neighbours)
- Home Assistant values, stock and crypto quotes, clocks, photo album, notifications, night mode
- Web interface with live preview, English and German
- Own screens as self-contained [widgets](docs/writing-a-widget.md)

## Installation

1. Download `installer.bin` and `firmware.bin` from [Releases](../../releases).
2. Open the update page of the stock firmware, `http://<device-ip>/update`, and upload
   `installer.bin`. (The stock firmware only accepts small images, hence two steps.)
3. The device restarts and shows the installer. It joins the Wi-Fi the stock firmware used, or
   opens the access point `esp-monitor-setup` (then use `http://192.168.4.1`).
4. Open the address shown on the display and upload `firmware.bin`.
5. Open `http://esp-monitor.local` (or the IP on the display), **set an admin password**, then
   location, screens and language.

Updates: upload a new `firmware.bin` in the web interface (System → Firmware).
Details, safe mode and going back to the stock firmware: [docs/flashing.md](docs/flashing.md).

## Building

Requires [PlatformIO](https://platformio.org/).

```bash
cp include/secrets.example.h include/secrets.h   # optional: Wi-Fi and admin password
pio run                                          # firmware
pio run -e installer                             # installer
ESP_HOST=<device-ip> pio run -t upload           # install over Wi-Fi
```

`include/secrets.h` is compiled into your binaries and is ignored by git. Never publish it or
binaries built with it.

## Privacy

The device connects only to:

| Service | When | Sent |
|---|---|---|
| NTP (default `ptbtime1.ptb.de`) | always | time request |
| `api.brightsky.dev` | location set | coordinates, time zone |
| Home Assistant (your network) | if configured | your token |
| `www.ls-tc.de`, `www.tradegatebsx.com`, `api.kraken.com` | quotes added | instrument ID |

HTTPS certificates are verified. No telemetry, no vendor cloud.

## Documentation

[Installing](docs/flashing.md) · [Architecture](docs/architecture.md) ·
[Writing a widget](docs/writing-a-widget.md) · [Translating](docs/translating.md) ·
[HTTP API](docs/api.md) · [Contributing](CONTRIBUTING.md) · [Security](SECURITY.md)

## License

[MIT](LICENSE). Third-party parts keep their licenses: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
