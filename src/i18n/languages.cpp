// Built-in languages. To add one: create lang_xx.cpp (copy lang_de.cpp), then add it here.
// English must stay first: it is the fallback for missing entries.
#include "i18n/i18n.h"

extern const Language LANG_en, LANG_de;

const Language *const LANGUAGES[] = {&LANG_en, &LANG_de};
const uint8_t LANGUAGE_COUNT = sizeof(LANGUAGES) / sizeof(LANGUAGES[0]);
