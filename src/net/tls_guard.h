// Keeps the software watchdog quiet during a TLS handshake.
//
// Verifying a certificate chain with P-384 signatures (Let's Encrypt's ECDSA chains) takes a few
// seconds of uninterrupted computation in BearSSL on the ESP8266, longer than the ~3 s after
// which the software watchdog resets the chip, even at 160 MHz. While a guard exists the software
// watchdog is off; the hardware watchdog (~8 s) still catches a real hang.
//
//   int code;
//   { TlsGuard g; code = http.GET(); }   // connect + handshake + request
#pragma once
#include <Arduino.h>

inline uint32_t tlsSlowestMs = 0;  // longest guarded section since start, for /api/status

struct TlsGuard {
  uint32_t t0;
  TlsGuard() : t0(millis()) { ESP.wdtDisable(); }
  ~TlsGuard() {
    ESP.wdtEnable(0);
    uint32_t d = millis() - t0;
    if (d > tlsSlowestMs) tlsSlowestMs = d;
  }
  TlsGuard(const TlsGuard &) = delete;
  TlsGuard &operator=(const TlsGuard &) = delete;
};
