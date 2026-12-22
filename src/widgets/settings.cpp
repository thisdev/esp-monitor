#include "widgets/settings.h"

#include "i18n/i18n.h"

static uint8_t inputs(const WidgetField &f) { return f.type == FIELD_TEXT && f.count ? f.count : 1; }
static size_t bytes(const WidgetField &f) { return f.type == FIELD_TEXT ? inputs(f) * f.size : sizeof(int16_t); }

// Calls fn(screen, field, data) for every field that has room in cfg.widgetData, until it returns
// false. Fields beyond WIDGET_DATA are left out (settingText() then returns "").
template <typename F>
static void eachField(F fn) {
  size_t at = 0;
  for (ScreenId i = SCR_BUILTIN_COUNT; i < screenCount(); i++) {
    const Screen &s = screenAt(i);
    for (uint8_t k = 0; k < s.fieldCount; k++) {
      size_t n = bytes(s.fields[k]);
      if (at + n > WIDGET_DATA) return;
      if (!fn(s, s.fields[k], cfg.widgetData + at)) return;
      at += n;
    }
  }
}

static uint8_t *find(const WidgetField &field) {
  uint8_t *p = nullptr;
  eachField([&](const Screen &, const WidgetField &f, uint8_t *d) {
    if (&f == &field) p = d;
    return !p;
  });
  return p;
}

static int16_t getNumber(const uint8_t *d) {  // not aligned
  int16_t v;
  memcpy(&v, d, sizeof(v));
  return v;
}
static void setNumber(uint8_t *d, int16_t v) { memcpy(d, &v, sizeof(v)); }

const char *settingText(const WidgetField &f, uint8_t i) {
  const uint8_t *d = find(f);
  return d && i < inputs(f) ? (const char *)d + i * f.size : "";
}

int settingNumber(const WidgetField &f) {
  const uint8_t *d = find(f);
  return d ? getNumber(d) : f.def;
}

void widgetDefaults() {
  eachField([](const Screen &, const WidgetField &f, uint8_t *d) {
    if (f.type != FIELD_TEXT) setNumber(d, f.def);
    return true;
  });
}

// {"<widget>": {"<field>": "text" | ["text", …] | number | bool}}. Empty inputs of a list are left out.
void widgetsToJson(JsonObject out) {
  eachField([&](const Screen &s, const WidgetField &f, uint8_t *d) {
    JsonVariant v = out[s.key][f.key].to<JsonVariant>();
    if (f.type == FIELD_NUMBER) v.set(getNumber(d));
    else if (f.type == FIELD_SWITCH) v.set(getNumber(d) != 0);
    else if (inputs(f) == 1) v.set((const char *)d);
    else {
      JsonArray a = v.to<JsonArray>();
      for (uint8_t i = 0; i < inputs(f); i++)
        if (d[i * f.size]) a.add((const char *)d + i * f.size);
    }
    return true;
  });
}

// The caller restores the old settings if this fails
bool widgetsFromJson(JsonVariantConst in, String &err) {
  if (in.isNull()) return true;
  bool ok = true;
  auto fail = [&](Str s, const char *arg) {
    char b[I18N_MAX_LEN + 48];
    snprintf(b, sizeof(b), T(s), arg);
    err = b;
    return ok = false;
  };
  eachField([&](const Screen &s, const WidgetField &f, uint8_t *d) {
    JsonVariantConst v = in[s.key][f.key];
    if (v.isNull()) return true;
    if (f.type == FIELD_SWITCH) {
      setNumber(d, v.as<bool>());
      return true;
    }
    if (f.type == FIELD_NUMBER) {
      int n = v.is<int>() ? v.as<int>() : INT32_MIN;
      if (n < f.min || n > f.max) return fail(S_E_WIDGET_VALUE, f.key);
      setNumber(d, n);
      return true;
    }
    memset(d, 0, bytes(f));
    uint8_t used = 0;
    auto add = [&](JsonVariantConst x) {
      const char *t = x.as<const char *>();
      if (!t) return fail(S_E_TEXT_EXPECTED, f.key);
      if (!t[0]) return true;
      if (used >= inputs(f) || strlen(t) >= f.size) return fail(S_E_TOO_LONG, f.key);
      char *dst = (char *)d + f.size * used++;
      strlcpy(dst, t, f.size);
      return !f.check || f.check(dst) || fail(S_E_WIDGET_VALUE, t);
    };
    if (!v.is<JsonArrayConst>()) return add(v);
    for (JsonVariantConst x : v.as<JsonArrayConst>())
      if (!add(x)) return false;
    return true;
  });
  return ok;
}

void widgetsNotify(const Config &before) {
  const Screen *last = nullptr;
  eachField([&](const Screen &s, const WidgetField &f, uint8_t *d) {
    if (&s != last && memcmp(d, before.widgetData + (d - cfg.widgetData), bytes(f))) {
      last = &s;
      if (s.changed) s.changed();
    }
    return true;
  });
}
