#pragma once
#include <Arduino.h>

#include "core/config.h"

// Quotes from Lang & Schwarz (www.ls-tc.de), Tradegate (www.tradegatebsx.com) and Kraken
// (api.kraken.com). No account or key is needed; only the instrument ID is sent.
//
// To add a source: add a value to MkSource (core/config.h), a fetch function below that fills
// a Parsed result, and its name in mkSourceName().

#define MK_N 96  // points of the price history

struct MkState {
  bool valid;
  float last;    // current price
  float ref;     // reference: previous close (exchanges) or price 24 h ago (Kraken)
  float hi, lo;  // high and low of the period
  time_t t0, t1; // time axis of the history (Unix time)
  float base;    // base of the packed history values
  uint32_t *q;   // history: MK_N 16-bit values, two per word (IRAM heap: 32-bit access only)
  time_t updated;  // last successful fetch
  time_t quoteTime;  // time of the last price according to the source (0 = unknown)
  char cur[4];   // currency: EUR, USD …
  char err[44];
};

extern MkState mk[MK_MAX];
extern uint32_t mkVersion;  // counts up on every change; screens redraw then

void mkBegin();
void mkClear();        // after the list changed
void mkRequest();      // fetch again now
void mkLoop();         // fetches at most one quote per call
int mkCount();         // number of configured quotes
float mkAt(const MkState &m, int k);  // history value k, NAN = no data
float mkChange(int i); // change in percent
const char *mkSourceName(uint8_t src);
const char *mkCurrencySign(const char *cur);
// Price with the separators of the current language and a fitting number of decimals (no currency)
void mkFormat(float v, char *buf, size_t n, bool sign = false);

// Search at L&S (for the web interface): calls cb(id, name, isin, category) for each hit.
bool mkSearch(const String &q, void (*cb)(const char *, const char *, const char *, const char *, void *),
              void *ctx, String &err);
