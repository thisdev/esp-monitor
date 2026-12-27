# Installing and updating

This page is about the **SmallTV-Ultra**. Other boards: [devices.md](devices.md). Updates over Wi-Fi
and safe mode are the same everywhere.

The SmallTV-Ultra has no USB-serial chip: its USB-C port only supplies power. All installs
happen over Wi-Fi through the device's update page. Opening the case is never needed.

## Before you start

1. Download `smalltv-ultra-installer.bin` and `smalltv-ultra-firmware.bin` from the releases, or build them with PlatformIO:
   `pio run -e installer` and `pio run`.
2. Optional: copy `include/secrets.example.h` to `include/secrets.h` and enter your Wi-Fi and an
   admin password (at least 8 characters). Without it the device opens the access point
   `esp-monitor-setup` and you set everything in the web interface. Never commit `secrets.h`.
3. Recommended: keep a copy of the stock firmware image (`FW-Smalltv-Ultra-V….bin`, published by
   GeekMagic) so you can go back later. The device cannot read out its own flash over Wi-Fi.

## First install (from the stock firmware)

The stock firmware keeps itself while it writes the new image, so it only accepts images up to
about 480 KB. esp-monitor is larger, so a small installer goes first.

1. Find the device's IP address (the stock firmware shows it on screen or in your router).
2. Install the installer:
   ```bash
   ESP_HOST=192.168.1.50 pio run -e installer -t upload
   ```
   or open `http://<ip>/update` in a browser and upload `.pio/build/installer/firmware.bin`.
   The script checks that the device answers like a SmallTV-Ultra before it uploads.
3. The device restarts and shows the installer screen. It joins your Wi-Fi (from `secrets.h`,
   or the network the stock firmware used, if it is still stored) or opens the access point
   `esp-monitor-setup` (then connect to it and use `192.168.4.1`).
4. Install the full firmware:
   ```bash
   ESP_HOST=<ip shown on the display> pio run -t upload
   ```
   or open the address shown on the display and upload `.pio/build/smalltv-ultra/firmware.bin`.
5. The device restarts with esp-monitor. Open `http://esp-monitor.local` and set it up.

## Updates

```bash
pio run -t upload                      # uses esp-monitor.local
ESP_HOST=192.168.1.50 pio run -t upload
```

The script reads the admin password from `include/secrets.h`. If you changed it in the web
interface, pass it as `ESP_PASS=…`. You can also upload the firmware file under System → Firmware in
the web interface.

## Safe mode

If the firmware crashes three times within 30 seconds of starting, it starts in safe mode: only
Wi-Fi, the web interface and the update page run, so a fixed firmware can always be installed.
`/api/status` then shows the reason of the restart, and on the ESP8266 also the crash cause and code
addresses from the stack; decode them with

```bash
~/.platformio/packages/toolchain-xtensa/bin/xtensa-lx106-elf-addr2line -pfiaC \
  -e .pio/build/smalltv-ultra/firmware.elf 0x40212345 0x40234567
```

## Back to the stock firmware

Upload the stock image (`FW-Smalltv-Ultra-V….bin` from GeekMagic) through esp-monitor's update
page, like any update. Settings and photos of esp-monitor are not used by the
stock firmware; it may ask you to set up Wi-Fi again.

## Flash layout

`eagle.flash.4m2m.ld`: up to 1 MB program, the same again for an update, 2 MB LittleFS for photos.
The settings are stored as JSON in the emulated EEPROM sector.
