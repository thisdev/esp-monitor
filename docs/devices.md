# Devices

| Device | Environment | Status | First install | Page |
|---|---|---|---|---|
| GeekMagic SmallTV-Ultra | `smalltv-ultra` | **supported**, main device | over Wi-Fi | [smalltv-ultra](devices/smalltv-ultra.md) |
| Waveshare ESP32-S3-Touch-AMOLED-1.8, version 2 (CO5300) | `waveshare-amoled-18` | **testing**: runs, see its page | over USB | [waveshare-amoled-18](devices/waveshare-amoled-18.md) |
| Waveshare ESP32-S3-Touch-AMOLED-1.8, version 1 (SH8601) | `waveshare-amoled-18` | **untested**: code is there, nobody ran it | over USB | [waveshare-amoled-18](devices/waveshare-amoled-18.md) |

What the status means:

- **supported**: used every day, checked before every release, binaries in the releases.
- **testing**: the maintainers have the device and the firmware runs on it. The page lists what was
  checked and what is missing.
- **untested**: should work, but nobody has confirmed it. Please report how it went.

**Not supported:** every other device, also other GeekMagic models (SmallTV Pro, …). They look alike
but have different hardware. Never install a firmware made for another device.

**Report how it runs on your device:** [open an issue](../../../issues/new/choose) and choose "Device
report". A report from daily use is what turns "testing" into "supported".

Got it running on another device? [porting.md](porting.md) shows how to add a board.

## Which one is running?

`GET /api/status` names the board (`"board":"waveshare-amoled-18"`). Firmware files carry the same
name, and the web interface and `scripts/ota-upload.sh` refuse a file for another board.
