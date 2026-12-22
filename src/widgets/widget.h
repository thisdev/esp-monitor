// Everything a widget needs. A widget is a folder src/widgets/<name>/ with one or more .cpp files;
// it registers itself, so no other file of the project has to change. Full guide with an
// example: docs/writing-a-widget.md. Smallest possible widget:
//
//   #include "widgets/widget.h"
//   using namespace ui;
//
//   #define TEXTS_EN(X) X(NAME, "Hello") X(DESC, "Says hello") X(HELLO, "Hello, world")
//   #define TEXTS_DE(X) X(NAME, "Hallo") X(DESC, "Sagt Hallo") X(HELLO, "Hallo, Welt")
//   WIDGET_TEXTS(TEXTS_EN)              // English: the ids, and the fallback for every language
//   WIDGET_TRANSLATION(de, TEXTS_DE)    // further languages, entries may be missing
//
//   static void draw(bool full) {
//     if (full) text(TX(HELLO), 120, 126, CENTER, L1, BG, F_T20);
//   }
//
//   REGISTER_WIDGET(.key = "hello", .defaultOn = false, .defaultSec = 10, .draw = draw);
//
// Rules:
//   * The English list must start with NAME and DESC: the name and one-line description shown in
//     the web interface (in every language the widget translates).
//   * key: lower-case letters, digits and "_", unique, never changed once released (settings are
//     stored under it).
//   * One WIDGET_TEXTS and one REGISTER_WIDGET per widget, in the same .cpp file.
#pragma once
#include <Arduino.h>

#include "core/config.h"
#include "i18n/i18n.h"
#include "screens/screens.h"
#include "ui/gfx.h"
#include "widgets/settings.h"

// ---------------------------------------------------------------- texts
#define WIDGET_TEXT_ID_(id, text) W_##id,
#define WIDGET_TEXT_DEF_(id, text) static const char t_##id[] PROGMEM = text;
#define WIDGET_TEXT_ROW_(id, text) {W_##id, t_##id},

// English texts of the widget. Defines the ids W_<ID> and TX(ID).
#define WIDGET_TEXTS(LIST)                                \
  enum : uint8_t { LIST(WIDGET_TEXT_ID_) W_TEXT_COUNT_ }; \
  static WidgetLang *widgetLangs_ = nullptr;              \
  WIDGET_TRANSLATION(en, LIST)

// One more language for the widget (code as in src/i18n/languages.cpp, e.g. de).
#define WIDGET_TRANSLATION(CODE, LIST)                                                    \
  namespace widget_text_##CODE {                                                          \
  LIST(WIDGET_TEXT_DEF_)                                                                  \
  static const WidgetTextRow rows[] PROGMEM = {LIST(WIDGET_TEXT_ROW_)};                   \
  static WidgetLang lang = {#CODE, rows, sizeof(rows) / sizeof(rows[0]), nullptr};        \
  __attribute__((used)) static const bool linked =                                        \
      (lang.next = widgetLangs_, widgetLangs_ = &lang, true);                             \
  }

// Text in the current language (English if it is not translated). Valid until T() or TX() has
// been called I18N_SLOTS more times, like T().
#define TX(id) widgetText(widgetLangs_, W_##id)

// ---------------------------------------------------------------- registration
// Fields as in struct Screen (screens/screens.h), named and in this order:
//   .key, .defaultOn, .defaultSec, .draw, and optionally .available, .enter, .cycles,
//   .loop, .changed, WIDGET_FIELDS(array)
#define WIDGET_FIELDS(ARRAY) .fields = ARRAY, .fieldCount = sizeof(ARRAY) / sizeof(ARRAY[0])
#define REGISTER_WIDGET(...)                                                                 \
  static_assert(W_NAME == 0 && W_DESC == 1, "the widget texts must start with NAME and DESC"); \
  static const Screen widget_ = {__VA_ARGS__, .texts = &widgetLangs_};                        \
  __attribute__((used)) static const bool widgetRegistered_ = registerScreen(&widget_)
