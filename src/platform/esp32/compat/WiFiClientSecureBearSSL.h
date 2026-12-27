// The part of the ESP8266's BearSSL client that this project uses, on top of mbedTLS
#pragma once
#include <WiFiClientSecure.h>

namespace BearSSL {

// Trust anchors as PEM. Must live as long as the client that uses them, as on the ESP8266.
class X509List {
 public:
  explicit X509List(const char *pem) : pem(pem) {}
  const char *const pem;
};

class Session {};

class WiFiClientSecure : public ::WiFiClientSecure {
 public:
  void setTrustAnchors(const X509List *list) { setCACert(list->pem); }
  // In milliseconds. The parameter is an int, so this doesn't replace the virtual function of the
  // ESP32 core, which HTTPClient calls with seconds.
  void setTimeout(int ms) {
    ::WiFiClientSecure::setTimeout((uint32_t)(ms + 999) / 1000);
    setHandshakeTimeout((ms + 999) / 1000);
  }
  int getLastSSLError(char *buf, size_t len) { return lastError(buf, len); }
  // mbedTLS uses the system time, and there is enough memory for its own buffers
  void setX509Time(time_t) {}
  void setSession(Session *) {}
  void setBufferSizes(int, int) {}
};

}  // namespace BearSSL
