#pragma once
#include <Arduino.h>
#include <ESP8266WiFi.h>

// Reads from the TCP client in blocks. Otherwise ArduinoJson fetches every byte from the network
// stack separately, which makes large responses (/api/states) about ten times slower.
class BufferedIn : public Stream {
 public:
  BufferedIn(WiFiClient &c, uint32_t timeoutMs) : cl(c), to(timeoutMs) {}
  int available() override { return (len - pos) + cl.available(); }
  int read() override { return fill() ? buf[pos++] : -1; }
  int peek() override { return fill() ? buf[pos] : -1; }
  size_t write(uint8_t) override { return 0; }

 private:
  WiFiClient &cl;
  uint32_t to;
  uint8_t buf[512];
  size_t pos = 0, len = 0;

  bool fill() {
    if (pos < len) return true;
    uint32_t start = millis();
    for (;;) {
      if (cl.available()) {
        int n = cl.read(buf, sizeof(buf));
        if (n > 0) {
          pos = 0;
          len = n;
          return true;
        }
      }
      if (!cl.connected() || millis() - start > to) return false;
      delay(1);
    }
  }
};

