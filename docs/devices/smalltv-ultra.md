# GeekMagic SmallTV-Ultra

Status: **supported** · environment `smalltv-ultra` · [all devices](../devices.md)

| Part | |
|---|---|
| Chip | ESP8266 (ESP-12F module), 160 MHz, about 80 KB RAM, 4 MB flash |
| Display | ST7789, 240×240 IPS over SPI; backlight with PWM on GPIO5, active low |
| Input | none |
| USB-C | power only, no USB-serial chip: every install runs over Wi-Fi |
| Name in the network | `esp-monitor.local` |

Pins: `platformio.ini` (`common.display_flags`), from
[devices.esphome.io](https://devices.esphome.io/devices/geekmagic-ultra/).

Installing, updating and going back to the stock firmware: [flashing.md](../flashing.md).

## Good to know

- RAM is the limit. TLS needs most of it, see the memory rules in
  [architecture.md](../architecture.md#memory-rules-esp8266).
- The case covers the outer pixels: keep text inside the safe area.
- A firmware without a working `/update` page can only be recovered by opening the case.

## Tested

Code for several boards (version after 0.5.1), 2026-12-27:

| | |
|---|---|
| Update over Wi-Fi from 0.5.1, settings kept | works |
| A file for the Waveshare board is refused by `ota-upload.sh` | works |
| Weather, mining watcher, balcony solar | works; 24 KB heap idle, as before |
| Photo upload | **not checked** since the change |
