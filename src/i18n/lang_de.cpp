// German (Deutsch)
#include "i18n/i18n.h"

// clang-format off
#define STRINGS(X) \
  X(DECIMAL, ",") \
  X(THOUSANDS, ".") \
  X(SUNDAY, "Sonntag") X(MONDAY, "Montag") X(TUESDAY, "Dienstag") X(WEDNESDAY, "Mittwoch") \
  X(THURSDAY, "Donnerstag") X(FRIDAY, "Freitag") X(SATURDAY, "Samstag") \
  X(SUN, "So") X(MON, "Mo") X(TUE, "Di") X(WED, "Mi") X(THU, "Do") X(FRI, "Fr") X(SAT, "Sa") \
  X(JANUARY, "Januar") X(FEBRUARY, "Februar") X(MARCH, "März") X(APRIL, "April") X(MAY, "Mai") \
  X(JUNE, "Juni") X(JULY, "Juli") X(AUGUST, "August") X(SEPTEMBER, "September") X(OCTOBER, "Oktober") \
  X(NOVEMBER, "November") X(DECEMBER, "Dezember") \
  X(DATE_LONG, "{W}, {D}. {M}") \
  X(DATE_SHORT, "{w} {D}") \
  X(HOUR, "%d Uhr") \
  X(TODAY, "Heute") \
  X(NOW, "Jetzt") \
  X(NOW_LOWER, "jetzt") \
  X(SETTING_TIME, "Zeit wird gestellt …") \
  X(WX_UNKNOWN, "Unbekannt") X(WX_SUNNY, "Sonnig") X(WX_CLEAR, "Klar") X(WX_PARTLY_DAY, "Teils bewölkt") \
  X(WX_PARTLY_NIGHT, "Teils bewölkt") X(WX_CLOUDY, "Bewölkt") X(WX_FOG, "Nebel") X(WX_WINDY, "Windig") \
  X(WX_RAIN, "Regen") X(WX_SLEET, "Schneeregen") X(WX_SNOW, "Schnee") X(WX_HAIL, "Hagel") \
  X(WX_THUNDER, "Gewitter") \
  X(WEATHER, "Wetter") \
  X(FORECAST, "VORHERSAGE") \
  X(NEXT_24H, "NÄCHSTE 24 STUNDEN") \
  X(DRY_24H, "Trocken in den nächsten 24 Std.") \
  X(WET_UNTIL, "%s bis etwa %s.") \
  X(WET_CONTINUES, "%s hält an.") \
  X(WET_FROM, "%s ab etwa %s.") \
  X(WX_LOADING, "Wetter wird geladen …") \
  X(SET_LOCATION, "Standort im Webinterface eintragen") \
  X(HIGH_LOW, "H: %s  T: %s") \
  X(CONN_FAILED, "Verbindung fehlgeschlagen") \
  X(WX_BAD_CURRENT, "Aktuelles Wetter: Antwort unlesbar") \
  X(WX_BAD_FORECAST, "Vorhersage: unerwartete Antwort") \
  X(WX_EMPTY, "Vorhersage leer") \
  X(WX_BAD_ALERTS, "Warnungen: Antwort unlesbar") \
  X(NO_LOCATION, "Kein Standort eingestellt") \
  X(TIME_NOT_SYNCED, "Uhrzeit noch nicht synchronisiert") \
  X(HA_TITLE, "Zuhause") \
  X(HA_PICK, "Im Webinterface Werte aus Home Assistant auswählen.") \
  X(HA_TOKEN_INVALID, "Token ungültig oder abgelaufen") \
  X(HA_DENIED, "Zugriff verweigert") \
  X(HA_UNREACHABLE, "Home Assistant nicht erreichbar") \
  X(HA_ERROR, "Fehler von Home Assistant") \
  X(HA_NOT_SET_UP, "Nicht eingerichtet") \
  X(HA_BAD_RESPONSE, "Antwort für %s unlesbar") \
  X(HA_NOT_FOUND, "Entität nicht gefunden: %s") \
  X(HA_SAVE_FIRST, "Adresse und Token zuerst speichern") \
  X(HA_MISSING, "fehlt") \
  X(HA_UNAVAILABLE, "n. v.") \
  X(ST_ON, "An") X(ST_OFF, "Aus") X(ST_OPEN, "Offen") X(ST_CLOSED, "Zu") X(ST_LOCKED, "Zu") \
  X(ST_UNLOCKED, "Offen") X(ST_JAMMED, "Blockiert") X(ST_OPENING, "Öffnet") X(ST_CLOSING, "Schließt") \
  X(ST_MOTION, "Bewegung") X(ST_CALM, "Ruhig") X(ST_WET, "Nass") X(ST_DRY, "Trocken") X(ST_LOW, "Schwach") \
  X(ST_OK, "OK") X(ST_ONLINE, "Online") X(ST_OFFLINE, "Offline") X(ST_ALARM, "Alarm") \
  X(ST_HOME, "Zuhause") X(ST_AWAY, "Unterwegs") X(ST_HEAT, "Heizen") X(ST_COOL, "Kühlen") X(ST_AUTO, "Auto") \
  X(ST_IDLE, "Bereit") X(ST_PLAYING, "Spielt") X(ST_PAUSED, "Pause") X(ST_STANDBY, "Standby") \
  X(ST_ARMED, "Scharf") X(ST_ARMED_HOME, "Scharf (da)") X(ST_DISARMED, "Unscharf") X(ST_DAY, "Tag") \
  X(ST_NIGHT, "Nacht") \
  X(MARKETS, "Kurse") \
  X(MK_LOADING, "wird geladen …") \
  X(MK_QUOTE_LOADING, "Kurs wird geladen …") \
  X(MK_STALE, "veraltet") \
  X(MK_24H, "24 Std.") \
  X(MK_HIGH, "Hoch") \
  X(MK_LOW, "Tief") \
  X(MK_NO_DATA, "Keine Kursdaten") \
  X(MK_NO_DATA_ID, "Keine Kursdaten (ID prüfen)") \
  X(MK_BAD_ISIN, "Antwort unlesbar (ISIN prüfen)") \
  X(MK_NO_PRICE_ISIN, "Kein Kurs (ISIN prüfen)") \
  X(MK_PAIR_UNKNOWN, "Paar unbekannt") \
  X(MK_UNREACHABLE, "%s nicht erreichbar") \
  X(PHOTOS, "Fotos") \
  X(NO_PHOTOS, "Noch keine Fotos. Im Webinterface unter „Fotos“ hochladen.") \
  X(SYSTEM, "System") \
  X(IP_ADDRESS, "IP-Adresse") \
  X(WIFI, "WLAN") \
  X(ACCESS_POINT, "Access Point") \
  X(UPTIME, "Laufzeit") \
  X(UPTIME_DAYS, "%u T. %u Std.") \
  X(UPTIME_HOURS, "%u Std. %u Min.") \
  X(MEMORY, "Speicher") \
  X(KB_FREE, "%u KB frei") \
  X(ERROR, "Fehler") \
  X(CONNECTED, "verbunden") \
  X(NOT_CONNECTED, "keine Verbindung") \
  X(NO_STORAGE, "kein Speicher") \
  X(FIRMWARE, "Firmware") \
  X(MESSAGE, "NACHRICHT") \
  X(CONNECTING_WIFI, "Verbinde mit WLAN") \
  X(NO_WIFI, "Kein WLAN") \
  X(AP_NAME, "Access Point: %s") \
  X(SAFE_MODE, "Safe Mode") \
  X(CRASHED, "Wiederholte Abstürze") \
  X(E_SCREENSHOT_MEMORY, "Zu wenig freier Speicher für einen Screenshot") \
  X(E_SEARCH_LENGTH, "Suchbegriff: 2–40 Zeichen") \
  X(E_SEARCH, "L&S-Suche: %s") \
  X(E_JSON, "Ungültiges JSON") \
  X(E_SAVE, "Speichern fehlgeschlagen") \
  X(E_PARAM, "Parameter fehlt: %s") \
  X(E_SCREEN, "Unbekannter Bildschirm") \
  X(E_TEXT_MISSING, "Text fehlt") \
  X(E_TEXT_LONG, "Text: höchstens 200 Zeichen") \
  X(E_NOT_FOUND, "Nicht gefunden") \
  X(E_NO_FS, "Kein Dateisystem") \
  X(E_CREATE_FILE, "Datei konnte nicht angelegt werden") \
  X(E_STORAGE_FULL, "Speicher voll") \
  X(E_UPLOAD_ABORTED, "Upload abgebrochen") \
  X(E_PHOTO_FORMAT, "Falsches Format (erwartet: RGB565 in Displaygröße)") \
  X(E_FORMAT, "Formatieren fehlgeschlagen") \
  X(E_TEXT_EXPECTED, "%s: Text erwartet") \
  X(E_TOO_LONG, "%s: zu lang") \
  X(E_COORDS, "Koordinaten ungültig") \
  X(E_WX_INTERVAL, "Wetter-Intervall: 10–240 Minuten") \
  X(E_NTP, "Zeitserver fehlt") \
  X(E_DURATION, "Anzeigedauer: 3–3600 Sekunden") \
  X(E_ACCENT, "Akzentfarbe: Format #RRGGBB") \
  X(E_NIGHT_START, "Nachtbeginn: Format HH:MM") \
  X(E_NIGHT_END, "Nachtende: Format HH:MM") \
  X(E_ADMIN_PASS, "Admin-Passwort: mindestens 8 Zeichen") \
  X(E_HA_URL, "Home-Assistant-Adresse: nur http:// im lokalen Netz, z. B. http://192.168.1.10:8123") \
  X(E_HA_INTERVAL, "Home-Assistant-Intervall: 5–3600 Sekunden") \
  X(E_HA_TILES, "Höchstens 6 Kacheln") \
  X(E_HA_ENTITY, "Entität ungültig: %s") \
  X(E_MK_INTERVAL, "Kurs-Intervall: 60–3600 Sekunden") \
  X(E_MK_COUNT, "Höchstens 6 Kurse") \
  X(E_MK_SOURCE, "Kursquelle: ls, tg oder kraken") \
  X(E_MK_ID_LS, "Kennung ungültig: %s (L&S-Instrument-ID)") \
  X(E_MK_ID_TG, "Kennung ungültig: %s (ISIN)") \
  X(E_MK_ID_KRAKEN, "Kennung ungültig: %s (Kraken-Paar, z. B. XBTEUR)") \
  X(E_MK_FOCUS, "Einzelansicht: ungültiger Eintrag") \
  X(E_WIDGET_VALUE, "Ungültiger Wert: %s") \
  X(E_LANG, "Unbekannte Sprache")
// clang-format on

I18N_LANGUAGE(de, "Deutsch", STRINGS)
