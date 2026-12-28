# Adding a device

The screens, widgets, data sources and the web interface are the same on every device. A device
needs a board folder, an environment in `platformio.ini` and a page in the docs. If its chip is an
ESP8266 or an ESP32 of any kind, that is all.

```
src/boards/board.h        what every board provides
src/boards/<board>/       one folder per device: display, backlight, touch
src/platform/platform.h   what every chip provides: restarts after a crash, memory
src/platform/esp8266/
src/platform/esp32/       with compat/: the ESP8266 libraries' names on the ESP32
docs/devices/<board>.md   hardware, how to install, what was tested
```

`<board>` is the same name everywhere: folder, environment, docs page, `board::ID`. PlatformIO allows
letters, digits, `-` and `_`.

## 1. Before you start

- **Back up the flash** if the device came with a firmware you may want back:
  `esptool --port <port> read-flash 0 ALL backup.bin`. The file contains your Wi-Fi password: never
  publish it.
- Check that you can always get back in: a USB port that can flash, or an update page.
- Find the pins and the display controller, best in the manufacturer's own example code.

## 2. The board folder

Implement `src/boards/board.h`:

| | |
|---|---|
| `ID` | the board's name, behind `BOARD_MARK` (copy the two lines from another board) |
| `HOSTNAME` | name in the network, different from the other boards |
| `begin()` | start the display, black picture, backlight off |
| `backlight(level)` | 0 (off) … 255 |
| `show()` | called after every drawing |
| `tapped()` | true once per tap or button press; `false` if there is neither |

Everything is laid out on a grid **240 units wide and at least 240 high**. There are two ways to get
that on the display:

- **The display has 240×240 pixels and TFT_eSPI knows its controller:** configure TFT_eSPI with build
  flags. `show()` stays empty. Example: `smalltv-ultra`.
- **Any other display:** build with `-D FRAME_BUFFER=1`. `ui::lcd` is then a picture in memory
  (115 KB for 240×240, so not on an ESP8266). `show()` sends it with your own driver.
  Example: `waveshare-amoled-18`.

For more pixels than 240×240, set the size of the picture with `-D SCREEN_W=…` and `-D SCREEN_H=…`.
A layout unit is then `SCREEN_W / 240` pixels, and a picture higher than wide gives the screens more
room (`ui::XH`). The fonts exist for the widths in `PICTURES` in `tools/mkfonts.py`; another width needs
a line there and a run of the script.

Check what your display driver returns: the screenshot in the web interface comes from memory and looks
right even if the display stays black.

Displays that can burn in (AMOLED) should move the picture a little from time to time.

## 3. The environment

Copy the environment of a board with the same chip in `platformio.ini`. `build_src_filter` picks one
platform and one board folder:

```ini
build_src_filter = ${common.src} +<platform/esp32/> +<boards/my-board/>
```

The partition table needs two app partitions, or updates over Wi-Fi don't work.

**ESP32:** the shared code uses the names of the ESP8266 core. `src/platform/esp32/compat/` maps them,
so there is no `#ifdef` in screens and widgets. If a new widget uses something that is missing there,
add it there and not to the widget.

**Another chip** needs a folder in `src/platform/`.

## 4. Test

Check these on the device and write the result on its page:

- [ ] Display: colours (red is red), orientation, nothing cut off, brightness and night mode
- [ ] Wi-Fi: access point `esp-monitor-setup`, joining a network, `http://<hostname>.local`
- [ ] HTTPS: weather for a location; `heap` in `/api/status` while idle and `heap_min`
- [ ] All screens and `GET /api/screenshot`
- [ ] Settings survive a restart; photos: format, upload, show, delete
- [ ] Update through the web interface, and a file for another board is refused
- [ ] Safe mode: with an `abort()` after 12 seconds in `loop()`, the third crash must lead to safe
      mode, and an update from there must work
- [ ] Runs for a day without a restart (`uptime`)

Then:

- [ ] `pio run` for **every** environment, without warnings from `src/`
- [ ] Line in [devices.md](devices.md), page in `docs/devices/`, line in the README
- [ ] New third-party code in [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md)

A device that only you own starts as **testing** in the list.
