// Home Assistant: up to 6 values as tiles, styled like the Apple Home app. Active devices get a
// light tile, warnings (open door, leak …) an orange one.
#include "core/config.h"
#include "screens/screens.h"
#include "sources/ha.h"
#include "ui/gfx.h"

using namespace ui;

static uint32_t drawnVersion = 0;
static bool drawnStale = false;

// Symbol from the entity domain and device class
static void haIcon(int i, float cx, float cy, float s, uint16_t c, uint32_t bg) {
  const char *e = cfg.haTiles[i].entity, *dc = ha.v[i].dclass;
  auto pre = [&](const char *p) { return !strncmp(e, p, strlen(p)); };
  auto is = [&](const char *d) { return !strcmp(dc, d); };
  if (is("temperature")) icThermo(cx, cy, s, c, bg);
  else if (is("humidity") || is("moisture") || is("water") || is("gas")) icDrop(cx, cy, s, c, bg);
  else if (is("power") || is("energy") || is("current") || is("voltage") || is("battery")) icBolt(cx, cy, s, c, bg);
  else if (is("door") || is("window") || is("garage_door") || is("opening") || pre("cover.")) icDoor(cx, cy, s, c, bg);
  else if (pre("person.") || pre("device_tracker.") || is("presence") || is("occupancy") || is("motion"))
    icPerson(cx, cy, s, c, bg);
  else if (pre("light.")) icBulb(cx, cy, s, c, bg);
  else if (pre("switch.") || pre("input_boolean.") || is("plug") || is("outlet")) icPlug(cx, cy, s, c, bg);
  else if (pre("lock.") || is("lock")) icLock(cx, cy, s, c, bg);
  else icDot(cx, cy, s, c, bg);
}

static bool numeric(const char *s) {
  if (!*s) return false;
  for (; *s; s++)
    if (!strchr("0123456789,.-+ ", *s)) return false;
  return true;
}

static void tile(int i, int x, int y, int w, int h, bool stale) {
  char val[32], unit[16];
  HaKind k = haFormat(ha.v[i], val, sizeof(val), unit, sizeof(unit));
  bool on = !stale && (k == HA_ACTIVE || k == HA_ALERT);
  uint16_t bg = on ? (k == HA_ALERT ? ORANGE : c565(242, 242, 247)) : CARD;
  uint16_t f1 = on ? TFT_BLACK : (stale || k == HA_UNAVAIL ? L3 : L1);
  uint16_t f2 = on ? c565(72, 72, 78) : L2;
  uint16_t ic = on ? (k == HA_ALERT ? TFT_BLACK : ACC) : (stale ? L3 : ACC);
  card(x, y, w, h, 14, bg);

  bool big = h >= 88, narrow = w < 150;
  float is = big ? 9 : narrow ? 6 : 7;
  const uint8_t *lf = narrow ? F_T11 : F_T13;  // narrow tiles: smaller label rather than "…"
  haIcon(i, x + 10 + is, y + 10 + is, is, ic, bg);
  int lx = x + 15 + 2 * (int)is;
  text(fit(haLabel(i), x + w - 8 - lx, lf), lx, y + 14 + (int)is, LEFT, f2, bg, lf);

  bool num = numeric(val);
  if (num && val[0] == '-') {  // typographic minus
    memmove(val + 3, val + 1, strlen(val));
    memcpy(val, "−", 3);
  }
  int wu = unit[0] ? width(unit, F_T13) + 4 : 0;
  // Never shorten numbers, use a smaller font instead (the number fonts have no "…")
  static const uint8_t *const STEPS[] = {F_NUM_L, F_NUM_M, F_T20, F_T16};
  const uint8_t *vf = num ? (big ? F_NUM_L : F_NUM_M) : (h >= 60 ? F_T20 : F_T16);
  if (num)
    for (int s = vf == F_NUM_L ? 0 : 1; s < 4 && width(val, vf = STEPS[s]) + wu > w - 22; s++) {
    }
  String v = num ? String(val) : fit(val, w - 22 - wu, vf);
  int base = y + h - (big ? 16 : 11);
  int wv = text(v, x + 12, base, LEFT, f1, bg, vf);
  if (unit[0]) text(unit, x + 12 + wv + 4, base, LEFT, f2, bg, F_T13);
}

void haDraw(bool full) {
  bool stale = haStale();
  if (!full && ha.version == drawnVersion && stale == drawnStale) return;
  if (!capturing()) {
    drawnVersion = ha.version;
    drawnStale = stale;
  }
  if (full) title(cfg.haTitle[0] ? cfg.haTitle : T(S_HA_TITLE));

  int idx[HA_TILES], n = 0;
  for (int i = 0; i < HA_TILES; i++)
    if (cfg.haTiles[i].entity[0]) idx[n++] = i;
  bool anyData = false;
  for (int k = 0; k < n; k++) anyData |= ha.v[idx[k]].valid || ha.v[idx[k]].missing;

  const int X0 = 12, Y0 = 40 + XH / 8, TW = W - 2 * X0, TH = SAFE_B - Y0, G = 8;
  if (!n || (!anyData && ha.error[0])) {
    tft.fillRect(0, Y0, W, H - Y0, BG);
    wrap(!n ? T(S_HA_PICK) : ha.error, 120, H / 2 + 6, 200, 20, 4, n ? ORANGE : L2, BG, F_T16);
    return;
  }
  int cols = n <= 3 ? 1 : 2, rows = (n + cols - 1) / cols;
  int tw = (TW - (cols - 1) * G) / cols, th = (TH - (rows - 1) * G) / rows;
  for (int k = 0; k < n; k++) {
    int c = k % cols, r = k / cols, w = tw;
    if (cols == 2 && k == n - 1 && n % 2) w = TW;  // odd count: last tile full width
    tile(idx[k], X0 + c * (tw + G), Y0 + r * (th + G), w, th, stale);
  }
}
