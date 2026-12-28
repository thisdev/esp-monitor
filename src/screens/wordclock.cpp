// Word clock: a letter grid in which the words of the time light up, in five-minute steps.
// The dots in the corners count the minutes in between.
//
// Each language has its own grid and rules. To add one, write a grid of 10 rows × 11 letters,
// the positions of its words and a function that lights them, then add it to CLOCKS below.
// Languages without a grid use the English one.
#include "screens/screens.h"
#include "ui/gfx.h"

using namespace ui;

static const int ROWS = 10, COLS = 11;
typedef bool Lit[ROWS][COLS];

struct Word {
  uint8_t row, col, len;
};
static void on(Lit &lit, const Word &w) {
  for (int i = 0; i < w.len; i++) lit[w.row][w.col + i] = true;
}

// ------------------------------------------------------------------ English
static const char *const GRID_EN[ROWS] = {"ITEISTWENTY", "QUARTERFIVE", "HALFTENPAST", "TOBONETWOXL", "THREEFOURVK",
                                          "FIVESIXQTEN", "SEVENEIGHTZ", "NINEELEVENW", "TWELVEXKLDQ", "MOCLOCKZPRS"};
static void lightEn(int h24, int m, Lit &lit) {
  static const Word IT = {0, 0, 2}, IS = {0, 3, 2}, TWENTY = {0, 5, 6}, QUARTER = {1, 0, 7}, FIVE = {1, 7, 4},
                    HALF = {2, 0, 4}, TEN = {2, 4, 3}, PAST = {2, 7, 4}, TO = {3, 0, 2}, OCLOCK = {9, 1, 6};
  static const Word HOURS[12] = {{8, 0, 6}, {3, 3, 3}, {3, 6, 3}, {4, 0, 5}, {4, 5, 4}, {5, 0, 4},
                                 {5, 4, 3}, {6, 0, 5}, {6, 5, 5}, {7, 0, 4}, {5, 8, 3}, {7, 4, 6}};
  int m5 = m / 5, h = (h24 + (m5 >= 7 ? 1 : 0)) % 12;  // from "twenty-five to" on, the next hour
  on(lit, IT);
  on(lit, IS);
  switch (m5) {
    case 0: on(lit, OCLOCK); break;
    case 1: case 11: on(lit, FIVE); break;
    case 2: case 10: on(lit, TEN); break;
    case 3: case 9: on(lit, QUARTER); break;
    case 4: case 8: on(lit, TWENTY); break;
    case 5: case 7: on(lit, TWENTY); on(lit, FIVE); break;
    case 6: on(lit, HALF); break;
  }
  if (m5 >= 1 && m5 <= 6) on(lit, PAST);
  if (m5 >= 7) on(lit, TO);
  on(lit, HOURS[h]);
}

// ------------------------------------------------------------------ German
static const char *const GRID_DE[ROWS] = {"ESKISTLFÜNF", "ZEHNZWANZIG", "DREIVIERTEL", "TGNACHVORJM", "HALBQZWÖLFP",
                                          "ZWEINSIEBEN", "KDREIRHFÜNF", "ELFNEUNVIER", "WACHTZEHNRS", "BSECHSFMUHR"};
static void lightDe(int h24, int m, Lit &lit) {
  static const Word ES = {0, 0, 2}, IST = {0, 3, 3}, FUENF = {0, 7, 4}, ZEHN = {1, 0, 4}, ZWANZIG = {1, 4, 7},
                    VIERTEL = {2, 4, 7}, NACH = {3, 2, 4}, VOR = {3, 6, 3}, HALB = {4, 0, 4}, UHR = {9, 8, 3},
                    EIN = {5, 2, 3};  // "ein Uhr"
  static const Word HOURS[12] = {{4, 5, 5}, {5, 2, 4}, {5, 0, 4}, {6, 1, 4}, {7, 7, 4}, {6, 7, 4},
                                 {9, 1, 5}, {5, 5, 6}, {8, 1, 4}, {7, 3, 4}, {8, 5, 4}, {7, 0, 3}};
  int m5 = m / 5, h = (h24 + (m5 >= 5 ? 1 : 0)) % 12;  // from "fünf vor halb" on, the next hour
  on(lit, ES);
  on(lit, IST);
  switch (m5) {
    case 0: on(lit, h == 1 ? EIN : HOURS[h]); on(lit, UHR); return;
    case 1: on(lit, FUENF); on(lit, NACH); break;
    case 2: on(lit, ZEHN); on(lit, NACH); break;
    case 3: on(lit, VIERTEL); on(lit, NACH); break;
    case 4: on(lit, ZWANZIG); on(lit, NACH); break;
    case 5: on(lit, FUENF); on(lit, VOR); on(lit, HALB); break;
    case 6: on(lit, HALB); break;
    case 7: on(lit, FUENF); on(lit, NACH); on(lit, HALB); break;
    case 8: on(lit, ZWANZIG); on(lit, VOR); break;
    case 9: on(lit, VIERTEL); on(lit, VOR); break;
    case 10: on(lit, ZEHN); on(lit, VOR); break;
    case 11: on(lit, FUENF); on(lit, VOR); break;
  }
  on(lit, HOURS[h]);
}

// ------------------------------------------------------------------ registry
struct WordClock {
  const char *lang;
  const char *const *grid;
  void (*light)(int h24, int m, Lit &lit);
};
static const WordClock CLOCKS[] = {{"en", GRID_EN, lightEn}, {"de", GRID_DE, lightDe}};

static const WordClock &clockFor(const char *lang) {
  for (const WordClock &c : CLOCKS)
    if (!strcmp(c.lang, lang)) return c;
  return CLOCKS[0];
}

// Letter c of a grid row as UTF-8 (rows may contain multi-byte letters such as Ü)
static String letter(const char *row, int c) {
  for (int i = 0; *row; i++) {
    int n = ((uint8_t)*row >= 0xC0) ? 2 : 1;
    if (i == c) return String(row).substring(0, n);
    row += n;
  }
  return "";
}

void wordsDraw(bool full) {
  if (!full && !newMinute()) return;
  const WordClock &wc = clockFor(i18nCurrent().code);
  Lit lit = {};
  int dots = 0;
  if (timeValid) {
    wc.light(now.tm_hour, now.tm_min, lit);
    dots = now.tm_min % 5;
  }
  const int CW = 18, RH = 19 + XH / 13, X0 = (W - COLS * CW) / 2, Y0 = (H - ROWS * RH) / 2;
  uint16_t off = c565(40, 40, 44);
  for (int r = 0; r < ROWS; r++)
    for (int c = 0; c < COLS; c++) {
      int cx = X0 + c * CW + CW / 2, base = Y0 + r * RH + RH / 2 + 5;
      if (!full) tft.fillRect(cx - CW / 2, base - 15, CW, RH, BG);
      text(letter(wc.grid[r], c), cx, base, CENTER, lit[r][c] ? L1 : off, BG, F_T16);
    }
  // minute dots in the corners, clockwise from the top left
  const int T = 15 + XH / 6, B = H - 15 - XH / 6;
  const int x[] = {15, 225, 225, 15}, y[] = {T, T, B, B};
  for (int i = 0; i < 4; i++) tft.fillSmoothCircle(x[i], y[i], 2.5f, i < dots ? ACC : off, BG);
}
