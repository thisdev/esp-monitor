// Translations for the display and the web API.
//
//   T(S_TODAY)                      -> "Today" / "Heute" …
//   snprintf(b, n, T(S_KB_FREE), kb)
//
// The texts live in flash (PROGMEM). T() copies the requested text into one of a few small RAM
// buffers, so the pointer stays valid until T() has been called I18N_SLOTS more times. Copy the
// text if you need to keep it longer.
#pragma once
#include <Arduino.h>

#include "i18n/strings.h"

#define I18N_ENUM(id, text) S_##id,
enum Str : uint16_t { I18N_STRINGS(I18N_ENUM) S_COUNT };
#undef I18N_ENUM

static const uint8_t I18N_SLOTS = 8;      // texts that can be in use at the same time
static const uint8_t I18N_MAX_LEN = 96;   // longer texts are cut

const char *T(Str s);
inline const char *T(int s) { return T((Str)s); }

struct I18nEntry {
  uint16_t id;
  const char *text;
};

struct Language {
  const char *code;  // ISO 639-1, e.g. "de"
  const char *name;  // name in the language itself, e.g. "Deutsch"
  const I18nEntry *rows;
  uint16_t count;
};

// All built-in languages; the first one (English) is the fallback. See i18n/languages.cpp.
extern const Language *const LANGUAGES[];
extern const uint8_t LANGUAGE_COUNT;

// Select the language by code. Unknown codes select English. Returns false for unknown codes.
bool i18nSet(const char *code);
const Language &i18nCurrent();
const Language *i18nFind(const char *code);

// Texts that belong to one widget (see widgets/widget.h): one list per language, linked
// together at start-up. Rows and texts are in flash.
struct WidgetTextRow {
  uint8_t id;
  const char *text;
};
struct WidgetLang {
  const char *code;
  const WidgetTextRow *rows;
  uint8_t count;
  WidgetLang *next;
};
// Text id in the current language, else English, else "". Same lifetime rules as T().
const char *widgetText(const WidgetLang *list, uint8_t id);
// Text id in the given language only, nullptr if missing. Copied into buf (for the web API).
const char *widgetTextIn(const WidgetLang *list, const char *code, uint8_t id, char *buf, size_t len);

// Defines a language in a lang_xx.cpp file:
//   #define STRINGS(X) X(TODAY, "Heute") X(NOW, "Jetzt") …
//   I18N_LANGUAGE(de, "Deutsch", STRINGS)
// Entries may be missing (English is shown instead) and may come in any order.
#define I18N_DEFINE_TEXT(id, text) static const char t_##id[] PROGMEM = text;
#define I18N_DEFINE_ROW(id, text) {S_##id, t_##id},
#define I18N_LANGUAGE(CODE, NAME, LIST)                                                     \
  namespace i18n_##CODE {                                                                   \
  LIST(I18N_DEFINE_TEXT)                                                                    \
  static const I18nEntry rows[] PROGMEM = {LIST(I18N_DEFINE_ROW)};                          \
  }                                                                                         \
  extern const Language LANG_##CODE;                                                        \
  const Language LANG_##CODE = {#CODE, NAME, i18n_##CODE::rows,                             \
                                sizeof(i18n_##CODE::rows) / sizeof(i18n_##CODE::rows[0])};
