# Translating

One setting (Display → Language) switches both the device and the web interface. A language can
be added in two independent parts; either works without the other.

## Display texts (firmware)

`src/i18n/strings.h` lists every text as `X(ID, "English text")`. A language is a file with the
same list in its language:

1. Copy `src/i18n/lang_de.cpp` to `src/i18n/lang_fr.cpp` (use the ISO 639-1 code).
2. Change the comment at the top and the macro at the end (code and the language's own name):
   ```cpp
   #define STRINGS(X) \
     X(DECIMAL, ",") \
     …
   I18N_LANGUAGE(fr, "Français", STRINGS)
   ```
3. Translate the texts. Missing entries fall back to English, so you can start small.
4. Add the language to `src/i18n/languages.cpp`:
   ```cpp
   extern const Language LANG_en, LANG_de, LANG_fr;
   const Language *const LANGUAGES[] = {&LANG_en, &LANG_de, &LANG_fr};
   ```

Notes:

- Keep `%s`, `%d`, `%u` placeholders in the same order and count.
- `DATE_LONG` / `DATE_SHORT` use `{W}` weekday, `{w}` short weekday, `{D}` day, `{M}` month name,
  `{m}` month number.
- `DECIMAL` and `THOUSANDS` are the number separators.
- The display is small: check the length on the device (`/api/screenshot`).
- The fonts contain ASCII, the Latin-1 letters (À–ÿ, Œ, œ) and common symbols. For other
  letters add them to `TEXT` in `tools/mkfonts.py` and regenerate the fonts (each glyph costs
  about 300 bytes of flash at 20 px).

### Widgets

Each widget in `src/widgets/<name>/` has its texts in its own file: an English list and one
`WIDGET_TRANSLATION(code, LIST)` per language. To translate a widget, add a list for your
language there (copy the English one). Missing widget translations show in English.

### Word clock

The word clock has a letter grid per language in `src/screens/wordclock.cpp`. Languages without
a grid use the English one. To add one, write a grid of 10 rows × 11 letters, the positions of
its words and a function that lights them for a given time, and add it to `CLOCKS`.

## Web interface

The English text in `web/index.html` is the key. A language is a JSON file
`web/i18n/<code>.json` that maps English to the translation:

```json
{
  "Save": "Enregistrer",
  "Brightness by day": "Luminosité le jour",
  "{0} photos · {1} of {2} KB used": "{0} photos · {1} sur {2} Ko utilisés"
}
```

1. Start a file with all keys: `python3 scripts/i18n_check.py --keys > web/i18n/fr.json`
2. Fill in the values. Empty values fall back to English.
3. Keep `{0}`, `{1}` and HTML such as `<code>…</code>` or `&amp;`.
4. Check: `python3 scripts/i18n_check.py` lists missing and unused entries for every language.

The web interface offers the languages the firmware knows, so add the firmware part too (at
least the file with a few entries and the line in `languages.cpp`).

When you change a text in `web/index.html`, the old key no longer matches: the checker shows it
as missing (new key) and unused (old key). Update the dictionaries in the same change.
