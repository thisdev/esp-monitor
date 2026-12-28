// Every text the firmware shows on the display or returns from the web API.
//
// This list is the reference: the English text is the default and the fallback for languages
// that do not translate an entry yet. To translate, see docs/translating.md.
//
// Rules for entries:
//   * Keep printf placeholders (%s, %d, %u …) in the same order in every language.
//   * Keep groups that are used as ranges (weekdays, months, weather conditions) in this order.
//   * Use "…" (U+2026) and "–" (U+2013); the display fonts contain them.
#pragma once

// clang-format off
#define I18N_STRINGS(X) \
  /* ---- number format ---- */ \
  X(DECIMAL, ".") \
  X(THOUSANDS, ",") \
  /* ---- dates (ranges, keep the order) ---- */ \
  X(SUNDAY, "Sunday") X(MONDAY, "Monday") X(TUESDAY, "Tuesday") X(WEDNESDAY, "Wednesday") \
  X(THURSDAY, "Thursday") X(FRIDAY, "Friday") X(SATURDAY, "Saturday") \
  X(SUN, "Sun") X(MON, "Mon") X(TUE, "Tue") X(WED, "Wed") X(THU, "Thu") X(FRI, "Fri") X(SAT, "Sat") \
  X(JANUARY, "January") X(FEBRUARY, "February") X(MARCH, "March") X(APRIL, "April") X(MAY, "May") \
  X(JUNE, "June") X(JULY, "July") X(AUGUST, "August") X(SEPTEMBER, "September") X(OCTOBER, "October") \
  X(NOVEMBER, "November") X(DECEMBER, "December") \
  /* {W} weekday, {w} short weekday, {D} day, {M} month name, {m} month number */ \
  X(DATE_LONG, "{W}, {M} {D}") \
  X(DATE_SHORT, "{w} {D}") \
  /* an hour on an axis or in a sentence, e.g. "18:00" or "18 Uhr" */ \
  X(HOUR, "%d:00") \
  X(TODAY, "Today") \
  X(NOW, "Now") \
  X(NOW_LOWER, "now") \
  X(SETTING_TIME, "Setting the time …") \
  /* ---- weather conditions (range, same order as WxIcon) ---- */ \
  X(WX_UNKNOWN, "Unknown") X(WX_SUNNY, "Sunny") X(WX_CLEAR, "Clear") X(WX_PARTLY_DAY, "Partly cloudy") \
  X(WX_PARTLY_NIGHT, "Partly cloudy") X(WX_CLOUDY, "Cloudy") X(WX_FOG, "Fog") X(WX_WINDY, "Windy") \
  X(WX_RAIN, "Rain") X(WX_SLEET, "Sleet") X(WX_SNOW, "Snow") X(WX_HAIL, "Hail") \
  X(WX_THUNDER, "Thunderstorm") \
  /* ---- weather screens ---- */ \
  X(WEATHER, "Weather") \
  X(FORECAST, "FORECAST") \
  X(NEXT_24H, "NEXT 24 HOURS") \
  X(DRY_24H, "Dry for the next 24 hours.") \
  X(WET_UNTIL, "%s until about %s.") \
  X(WET_CONTINUES, "%s continues.") \
  X(WET_FROM, "%s from about %s.") \
  X(WX_LOADING, "Loading weather …") \
  X(SET_LOCATION, "Set your location in the web interface") \
  X(HIGH_LOW, "H: %s  L: %s") \
  /* ---- weather errors ---- */ \
  X(CONN_FAILED, "Connection failed") \
  X(WX_BAD_CURRENT, "Current weather: unreadable response") \
  X(WX_BAD_FORECAST, "Forecast: unexpected response") \
  X(WX_EMPTY, "Forecast is empty") \
  X(WX_BAD_ALERTS, "Warnings: unreadable response") \
  X(NO_LOCATION, "No location set") \
  X(TIME_NOT_SYNCED, "Time is not synchronised yet") \
  /* ---- Home Assistant ---- */ \
  X(HA_TITLE, "Home") \
  X(HA_PICK, "Choose values from Home Assistant in the web interface.") \
  X(HA_TOKEN_INVALID, "Token invalid or expired") \
  X(HA_DENIED, "Access denied") \
  X(HA_UNREACHABLE, "Home Assistant unreachable") \
  X(HA_ERROR, "Error from Home Assistant") \
  X(HA_NOT_SET_UP, "Not set up") \
  X(HA_BAD_RESPONSE, "Unreadable response for %s") \
  X(HA_NOT_FOUND, "Entity not found: %s") \
  X(HA_SAVE_FIRST, "Save the address and token first") \
  X(HA_MISSING, "missing") \
  X(HA_UNAVAILABLE, "n/a") \
  X(ST_ON, "On") X(ST_OFF, "Off") X(ST_OPEN, "Open") X(ST_CLOSED, "Closed") X(ST_LOCKED, "Locked") \
  X(ST_UNLOCKED, "Unlocked") X(ST_JAMMED, "Jammed") X(ST_OPENING, "Opening") X(ST_CLOSING, "Closing") \
  X(ST_MOTION, "Motion") X(ST_CALM, "Clear") X(ST_WET, "Wet") X(ST_DRY, "Dry") X(ST_LOW, "Low") \
  X(ST_OK, "OK") X(ST_ONLINE, "Online") X(ST_OFFLINE, "Offline") X(ST_ALARM, "Alarm") \
  X(ST_HOME, "Home") X(ST_AWAY, "Away") X(ST_HEAT, "Heat") X(ST_COOL, "Cool") X(ST_AUTO, "Auto") \
  X(ST_IDLE, "Idle") X(ST_PLAYING, "Playing") X(ST_PAUSED, "Paused") X(ST_STANDBY, "Standby") \
  X(ST_ARMED, "Armed") X(ST_ARMED_HOME, "Armed (home)") X(ST_DISARMED, "Disarmed") X(ST_DAY, "Day") \
  X(ST_NIGHT, "Night") \
  /* ---- markets ---- */ \
  X(MARKETS, "Markets") \
  X(MK_LOADING, "loading …") \
  X(MK_QUOTE_LOADING, "Loading quote …") \
  X(MK_STALE, "stale") \
  X(MK_24H, "24 h") \
  X(MK_HIGH, "High") \
  X(MK_LOW, "Low") \
  X(MK_NO_DATA, "No price data") \
  X(MK_NO_DATA_ID, "No price data (check the ID)") \
  X(MK_BAD_ISIN, "Unreadable response (check the ISIN)") \
  X(MK_NO_PRICE_ISIN, "No price (check the ISIN)") \
  X(MK_PAIR_UNKNOWN, "unknown pair") \
  X(MK_UNREACHABLE, "%s unreachable") \
  /* ---- photos, system, messages ---- */ \
  X(PHOTOS, "Photos") \
  X(NO_PHOTOS, "No photos yet. Upload them in the web interface under “Photos”.") \
  X(SYSTEM, "System") \
  X(IP_ADDRESS, "IP address") \
  X(WIFI, "Wi-Fi") \
  X(ACCESS_POINT, "Access point") \
  X(UPTIME, "Uptime") \
  X(UPTIME_DAYS, "%u d %u h") \
  X(UPTIME_HOURS, "%u h %u min") \
  X(MEMORY, "Memory") \
  X(KB_FREE, "%u KB free") \
  X(ERROR, "Error") \
  X(CONNECTED, "connected") \
  X(NOT_CONNECTED, "not connected") \
  X(NO_STORAGE, "no storage") \
  X(FIRMWARE, "Firmware") \
  X(MESSAGE, "MESSAGE") \
  X(CONNECTING_WIFI, "Connecting to Wi-Fi") \
  X(NO_WIFI, "No Wi-Fi") \
  X(AP_NAME, "Access point: %s") \
  X(SAFE_MODE, "Safe mode") \
  X(CRASHED, "Repeated crashes") \
  /* ---- web API errors ---- */ \
  X(E_SCREENSHOT_MEMORY, "Not enough free memory for a screenshot") \
  X(E_SEARCH_LENGTH, "Search term: 2–40 characters") \
  X(E_SEARCH, "L&S search: %s") \
  X(E_JSON, "Invalid JSON") \
  X(E_SAVE, "Saving failed") \
  X(E_PARAM, "Parameter missing: %s") \
  X(E_SCREEN, "Unknown screen") \
  X(E_TEXT_MISSING, "Text missing") \
  X(E_TEXT_LONG, "Text: at most 200 characters") \
  X(E_NOT_FOUND, "Not found") \
  X(E_NO_FS, "No file system") \
  X(E_CREATE_FILE, "Could not create the file") \
  X(E_STORAGE_FULL, "Storage full") \
  X(E_UPLOAD_ABORTED, "Upload aborted") \
  X(E_PHOTO_FORMAT, "Wrong format (expected RGB565 in the size of the display)") \
  X(E_FORMAT, "Formatting failed") \
  /* ---- settings validation ---- */ \
  X(E_TEXT_EXPECTED, "%s: text expected") \
  X(E_TOO_LONG, "%s: too long") \
  X(E_COORDS, "Invalid coordinates") \
  X(E_WX_INTERVAL, "Weather interval: 10–240 minutes") \
  X(E_NTP, "Time server missing") \
  X(E_DURATION, "Display time: 3–3600 seconds") \
  X(E_ACCENT, "Accent colour: format #RRGGBB") \
  X(E_NIGHT_START, "Night start: format HH:MM") \
  X(E_NIGHT_END, "Night end: format HH:MM") \
  X(E_ADMIN_PASS, "Admin password: at least 8 characters") \
  X(E_HA_URL, "Home Assistant address: only http:// in the local network, e.g. http://192.168.1.10:8123") \
  X(E_HA_INTERVAL, "Home Assistant interval: 5–3600 seconds") \
  X(E_HA_TILES, "At most 6 tiles") \
  X(E_HA_ENTITY, "Invalid entity: %s") \
  X(E_MK_INTERVAL, "Quote interval: 60–3600 seconds") \
  X(E_MK_COUNT, "At most 6 quotes") \
  X(E_MK_SOURCE, "Quote source: ls, tg or kraken") \
  X(E_MK_ID_LS, "Invalid ID: %s (L&S instrument ID)") \
  X(E_MK_ID_TG, "Invalid ID: %s (ISIN)") \
  X(E_MK_ID_KRAKEN, "Invalid ID: %s (Kraken pair, e.g. XBTEUR)") \
  X(E_MK_FOCUS, "Single view: invalid entry") \
  X(E_WIDGET_VALUE, "Invalid value: %s") \
  X(E_LANG, "Unknown language")
// clang-format on
