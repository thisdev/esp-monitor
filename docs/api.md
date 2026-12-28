# HTTP API

All endpoints use HTTP basic auth with the user `admin` and the admin password (none if no
password is set). Responses are JSON; errors are `{"ok": false, "error": "…"}` with a 4xx/5xx
status, the message in the device language.

Examples use `esp-monitor.local` (Waveshare board: `esp-monitor-amoled.local`); replace `PASSWORD`.

## Notifications

`POST /api/notify` shows a message card until the time runs out.

```bash
curl -u admin:PASSWORD -X POST http://esp-monitor.local/api/notify \
  -H 'Content-Type: application/json' \
  -d '{"text":"The laundry is done!","seconds":20,"color":"#ff9f0a"}'
```

| Field | | |
|---|---|---|
| `text` | required | up to 200 characters |
| `seconds` | 3–600 | default 15 |
| `color` | `#rrggbb` | default: accent colour |

Form parameters (`?text=…&seconds=…&color=…`) work too.

Home Assistant `rest_command`:

```yaml
rest_command:
  smalltv_notify:
    url: http://esp-monitor.local/api/notify
    method: post
    username: admin
    password: !secret smalltv_password
    content_type: application/json
    payload: '{"text":"{{ text }}","seconds":{{ seconds | default(20) }}}'
```

## Display

| Endpoint | |
|---|---|
| `POST /api/screen?id=<key>` | show a screen now (keys: `GET /api/meta`) |
| `POST /api/brightness?value=0..255` | preview a brightness for 10 seconds |
| `GET /api/screenshot` | the current screen as a 24-bit BMP, 240×240 (Waveshare AMOLED: 360×438) |
| `GET /api/screenshot?sim=HHMM&icon=N` | home screen preview at another time of day / with weather icon N (0–12, order of `WxIcon` in `src/sources/weather.h`) |
| `GET /api/screenshot?lang=en&place=Berlin` | any screen in another language / with another place name; the settings stay unchanged |

## Information

| Endpoint | |
|---|---|
| `GET /api/status` | firmware, board, size of the picture, Wi-Fi, uptime, free heap, current screen, data source state, crash info |
| `GET /api/meta` | languages and screens this firmware offers, whether a password is set |
| `GET /api/weather` | current weather, days, hours, warnings |
| `GET /api/ha/values` | current Home Assistant tile values |
| `GET /api/ha/entities` | all entities of the connected Home Assistant (streamed) |
| `GET /api/markets` | configured quotes with price and change |
| `GET /api/markets/search?q=…` | search instruments at Lang & Schwarz |

`POST /api/weather/refresh`, `/api/ha/refresh`, `/api/markets/refresh` fetch now.

## Settings

`GET /api/config` returns all settings except secrets (`wifi_pass_set`, `admin_pass_set`,
`ha_token_set` say whether one is stored). `POST /api/config` with a JSON object changes the keys
it contains and leaves the rest:

```bash
curl -u admin:PASSWORD -X POST http://esp-monitor.local/api/config \
  -H 'Content-Type: application/json' -d '{"lang":"de","brightness":120}'
```

| Key | |
|---|---|
| `lang` | language code (`GET /api/meta`) |
| `lat`, `lon`, `loc_name` | location (`null` clears it), optional place name |
| `weather_min` | 10–240 minutes |
| `alerts` | severe weather warnings on/off |
| `tz_iana`, `tz_posix`, `ntp` | time zone (POSIX rule is what the device uses), time server |
| `screens` | `{"home":{"en":true,"sec":30}, …}`, 3–3600 seconds |
| `accent`, `brightness` | `#rrggbb`, 0–255 |
| `night_en`, `night_start`, `night_end`, `night_brightness`, `night_clock_only` | night mode, times as `HH:MM` |
| `wifi_ssid`, `wifi_pass` | Wi-Fi (the device restarts) |
| `admin_pass` | at least 8 characters, empty = default from build time (restarts) |
| `ha_en`, `ha_url`, `ha_token`, `ha_poll`, `ha_title`, `ha_home`, `ha_tiles` | Home Assistant: on/off, access; tiles `[{"entity":"sensor.x","label":""}]`, up to 6 |
| `mk`, `mk_poll`, `mk_focus` | quotes `[{"src":"ls|tg|kraken","id":"…","name":"…"}]`, up to 6; poll 60–3600 s; single-quote index or -1 |
| `widgets` | settings of widgets, fields as listed in `GET /api/meta`, e.g. `{"mining":{"miners":["192.168.1.50"],"poll":15}}` |

The response is `{"ok":true,"reboot":false}`; with `reboot: true` the device restarts.

## Photos

| Endpoint | |
|---|---|
| `GET /api/photos` | list and storage use |
| `POST /api/photos` | multipart upload, field `photo`: raw RGB565, high byte first, in the size `picture` from `/api/status` (240×240: 115,200 bytes) |
| `GET /api/photo?name=…` | one photo (raw) |
| `DELETE /api/photo?name=…` | delete one |
| `POST /api/fs/format` | format the photo storage |

## System

| Endpoint | |
|---|---|
| `POST /api/reboot` | restart |
| `POST /api/factory` | reset all settings (photos stay) |
| `GET/POST /update` | firmware update (multipart field `firmware`) |
