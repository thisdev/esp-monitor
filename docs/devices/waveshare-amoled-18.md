# Waveshare ESP32-S3-Touch-AMOLED-1.8

Status: **testing** (version 2), **untested** (version 1) · environment `waveshare-amoled-18` ·
[all devices](../devices.md)

| Part | |
|---|---|
| Chip | ESP32-S3, 2 × 240 MHz, 8 MB PSRAM (octal), 16 MB flash (quad) |
| Display | AMOLED 368×448 over QSPI: D0–D3 = 4, 5, 6, 7, clock 11, CS 12; reset over the port expander (TCA9554, I²C 0x20, pins 0–2) |
| Controllers | version 1: display SH8601, touch FT3168 (I²C 0x38); version 2: CO5300, CST816 (0x15) |
| Touch | I²C SDA 15, SCL 14, interrupt 21 |
| USB-C | power, serial console and flashing |
| Also on board, not used | AXP2101 (battery), ES8311 (audio), QMI8658 (motion), PCF85063 (clock), SD card |
| Name in the network | `esp-monitor-amoled.local` |

The firmware finds out the version by itself (serial console: `board: version 2`). Pins and start
sequence: the manufacturer's
[examples](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-1.8).

## What is different from the SmallTV-Ultra

- The screens are drawn in the resolution of the display (360×438 pixels) and are higher than on the
  SmallTV-Ultra: larger digits, higher charts, more room between the lines.
- The picture moves by a pixel every few minutes, in the margin of 8 and 10 pixels, so nothing burns in. Night mode with the display
  off helps too.
- Photos have 360×438 pixels. Photos uploaded with 0.6.0 (240×240) are not shown any more. The web
  interface lists them as empty tiles: delete them there (✕) and upload them again.
- A tap on the display shows the next screen or closes a notification. At night the first tap lights up
  the dimmed display; 30 seconds after the last one it dims again.

## First install over USB

1. **Back up what is on it**, if you want it back. The file contains your Wi-Fi password.
   ```bash
   esptool --port /dev/cu.usbmodem101 read-flash 0 ALL backup.bin
   ```
2. Build and install:
   ```bash
   pio run -e waveshare-amoled-18 -t upload
   ```
   or write the release file, which also deletes stored Wi-Fi networks:
   ```bash
   esptool --port /dev/cu.usbmodem101 write-flash 0 waveshare-amoled-18-usb.bin
   ```
3. If the device knows no Wi-Fi network, it opens the access point `esp-monitor-setup`: connect to it
   and open `http://192.168.4.1`.
4. Open `http://esp-monitor-amoled.local` and **set an admin password** (System).

If the port doesn't show up: hold BOOT, plug in the cable, release BOOT.

Back to the old firmware: `esptool --port <port> write-flash 0 backup.bin`.

## Updates over Wi-Fi

In the web interface (System → Firmware) with `.pio/build/waveshare-amoled-18/firmware.bin` or
`waveshare-amoled-18-firmware.bin`, or:

```bash
ESP_HOST=esp-monitor-amoled.local ./scripts/ota-upload.sh .pio/build/waveshare-amoled-18/firmware.bin
```

## Tested

Version 2, firmware 0.7.0, 2026-12-28: the screens in full resolution, checked on the display by the
maintainer (sharp, nothing cut off by the round corners); the release file starts and joins the stored
Wi-Fi network.

Version 2, firmware 0.6.0, 2026-12-27:

| | |
|---|---|
| Joining a stored Wi-Fi network, `esp-monitor-amoled.local` | works |
| Weather, quotes and balcony solar over HTTPS | works; about 235 KB heap idle, 177 KB at the lowest |
| All screens on the display, checked by the maintainer | works |
| Settings after a restart, photos | works |
| Update over Wi-Fi; a file for the SmallTV-Ultra is refused | works |
| Safe mode after three crashes, update from there | works |
| Picture on the display itself, centred, nothing cut off | works |
| Tap for the next screen | works |
| Access point `esp-monitor-setup` | **not checked yet** |
| Running for a day or longer | **not checked yet** |
