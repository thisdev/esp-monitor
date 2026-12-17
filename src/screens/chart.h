// Price chart shared by the market screens
#pragma once
#include "sources/markets.h"

// Value range of the series including the reference line, with some padding
bool mkRange(const MkState &m, float &lo, float &hi, int &lastIdx);

// Line of the series in X0..X1 / Y0..Y1. area: fill below, fading out. lw: line width.
// dot: mark the last value. step > 1: average over step points for a calmer small chart.
void mkChart(const MkState &m, int X0, int Y0, int X1, int Y1, uint16_t col, uint16_t bg, bool area, float lw,
             bool dot, int step = 1);

// Time axis below a chart: a label every 4 or 6 hours
void mkAxis(const MkState &m, int x0, int x1, int y, uint16_t col);

// Price with the decimal and thousands separators of the language, optionally with currency
String mkPrice(int i, bool withCurrency);
