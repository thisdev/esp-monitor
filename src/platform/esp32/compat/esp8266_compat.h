// Lets code written for the ESP8266 Arduino core build on the ESP32.
//
// The shared code (screens, sources, widgets) uses the names of the ESP8266 core. For ESP32 boards
// this header is included before every file in src/ (see platformio.ini), and this folder has a
// small header for each ESP8266 library. So a widget needs no #ifdef to run on both chips.
#pragma once
#ifdef __cplusplus
#include <Arduino.h>
#include <LittleFS.h>
#include <WiFi.h>

// ---------------------------------------------------------------- ESP
class EspCompat : public EspClass {
 public:
  uint32_t getChipId() { return (uint32_t)(getEfuseMac() >> 24); }
  uint8_t getHeapFragmentation() {  // in %
    uint32_t free = getFreeHeap();
    return free ? 100 - (uint64_t)getMaxAllocHeap() * 100 / free : 0;
  }
  // The main loop has no watchdog here, and a TLS handshake is fast
  void wdtDisable() {}
  void wdtEnable(uint32_t) {}
};
extern EspCompat espCompat;
#define ESP espCompat

// ---------------------------------------------------------------- Wi-Fi and time
class WiFiCompat : public WiFiClass {
 public:
  using WiFiClass::hostByName;
  int hostByName(const char *host, IPAddress &ip, uint32_t /* timeoutMs */) {
    return WiFiClass::hostByName(host, ip);
  }
};
extern WiFiCompat wifiCompat;
#define WiFi wifiCompat

inline void configTime(const char *tz, const char *server) { configTzTime(tz, server); }

// ---------------------------------------------------------------- file system
struct FSInfo {
  size_t totalBytes, usedBytes;
};
struct LittleFSConfig {
  bool autoFormat = true;
  void setAutoFormat(bool on) { autoFormat = on; }
};
class Dir {
 public:
  explicit Dir(fs::File d) : dir(d) {}
  bool next() {
    if (!dir) return false;
    file = dir.openNextFile();
    return (bool)file;
  }
  String fileName() { return file.name(); }
  size_t fileSize() { return file.size(); }

 private:
  fs::File dir, file;
};
class LittleFSCompat : public fs::LittleFSFS {
 public:
  void setConfig(const LittleFSConfig &c) { config = c; }
  bool begin() { return fs::LittleFSFS::begin(config.autoFormat); }
  Dir openDir(const char *path) { return Dir(open(path)); }
  void info(FSInfo &i) { i = {totalBytes(), usedBytes()}; }

 private:
  LittleFSConfig config;
};
extern LittleFSCompat littleFsCompat;
#define LittleFS littleFsCompat
#endif
