#include "i18n/i18n.h"

static const Language *current = nullptr;

const Language *i18nFind(const char *code) {
  for (uint8_t i = 0; i < LANGUAGE_COUNT; i++)
    if (code && !strcmp(LANGUAGES[i]->code, code)) return LANGUAGES[i];
  return nullptr;
}

bool i18nSet(const char *code) {
  const Language *l = i18nFind(code);
  current = l ? l : LANGUAGES[0];
  return l != nullptr;
}

const Language &i18nCurrent() { return current ? *current : *LANGUAGES[0]; }

// The tables are in flash: read them word by word
static const char *lookup(const Language &l, uint16_t id) {
  for (uint16_t i = 0; i < l.count; i++)
    if (pgm_read_word(&l.rows[i].id) == id) return (const char *)pgm_read_ptr(&l.rows[i].text);
  return nullptr;
}

// Copy a flash text into the next RAM slot
static const char *toSlot(const char *p) {
  static char slots[I18N_SLOTS][I18N_MAX_LEN];
  static uint8_t next = 0;
  char *out = slots[next];
  next = (next + 1) % I18N_SLOTS;
  if (!p) {
    out[0] = 0;
    return out;
  }
  strncpy_P(out, p, I18N_MAX_LEN - 1);
  out[I18N_MAX_LEN - 1] = 0;
  return out;
}

const char *T(Str s) {
  const char *p = lookup(i18nCurrent(), s);
  if (!p && current != LANGUAGES[0]) p = lookup(*LANGUAGES[0], s);
  return toSlot(p);
}

// ---------------------------------------------------------------- widget texts
static const char *widgetLookup(const WidgetLang *list, const char *code, uint8_t id) {
  for (const WidgetLang *l = list; l; l = l->next) {
    if (strcmp(l->code, code)) continue;
    for (uint8_t i = 0; i < l->count; i++)
      if (pgm_read_byte(&l->rows[i].id) == id) return (const char *)pgm_read_ptr(&l->rows[i].text);
  }
  return nullptr;
}

const char *widgetText(const WidgetLang *list, uint8_t id) {
  const char *p = widgetLookup(list, i18nCurrent().code, id);
  if (!p) p = widgetLookup(list, "en", id);
  return toSlot(p);
}

const char *widgetTextIn(const WidgetLang *list, const char *code, uint8_t id, char *buf, size_t len) {
  const char *p = widgetLookup(list, code, id);
  if (!p || !len) return nullptr;
  strncpy_P(buf, p, len - 1);
  buf[len - 1] = 0;
  return buf;
}
