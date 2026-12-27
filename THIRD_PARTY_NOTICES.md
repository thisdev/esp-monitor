# Third-party notices

esp-monitor itself is under the [MIT license](LICENSE). These parts come from others and keep
their own licenses.

## In this repository

| Part | Files | License |
|---|---|---|
| [Inter](https://rsms.me/inter/) typeface by Rasmus Andersson and the Inter Project Authors, rendered to bitmaps by `tools/mkfonts.py` | `include/fonts/*.h` | SIL Open Font License 1.1, see [include/fonts/OFL.txt](include/fonts/OFL.txt) |
| `StackThunk.cpp` of the [ESP8266 Arduino core](https://github.com/esp8266/Arduino), copyright Earle F. Philhower III, with a larger stack | `src/platform/esp8266/stack_thunk.cpp` | GNU LGPL 2.1 or later (header in the file) |
| Root certificates of ISRG (Let's Encrypt), Google Trust Services and Starfield | `src/net/ca_*.h` | public trust anchors, as published by the certificate authorities |

## Fetched at build time (part of firmware binaries)

| Part | License |
|---|---|
| [ESP8266 Arduino core](https://github.com/esp8266/Arduino) (with BearSSL, lwIP, Espressif NONOS SDK) | LGPL 2.1 or later; bundled components under their own licenses |
| [ESP32 Arduino core](https://github.com/espressif/arduino-esp32) (with ESP-IDF, FreeRTOS, lwIP, mbedTLS), ESP32 boards only | LGPL 2.1 or later; bundled components under their own licenses (ESP-IDF and mbedTLS: Apache 2.0) |
| [TFT_eSPI](https://github.com/Bodmer/TFT_eSPI) by Bodmer | FreeBSD license, parts MIT (see its `license.txt`) |
| [ArduinoJson](https://arduinojson.org/) by Benoît Blanchon | MIT |

If you distribute firmware binaries, include this file and the licenses above. For the LGPL parts
(the Arduino cores and `stack_thunk.cpp`) the complete source of this firmware is available in this
repository, which allows relinking with a changed version of those parts.

## Data services

The firmware fetches data from these services; their terms apply to the data:

- Weather: [Bright Sky](https://brightsky.dev) (Deutscher Wetterdienst open data; DWD terms:
  attribution "Deutscher Wetterdienst")
- Quotes: Lang & Schwarz TradeCenter, Tradegate Exchange, Kraken. The data is for personal use;
  check the providers' terms before any other use.
