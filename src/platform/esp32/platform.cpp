#include "platform/platform.h"

#include <esp_system.h>

EspCompat espCompat;
WiFiCompat wifiCompat;
LittleFSCompat littleFsCompat;

// HTTPS requests run in the main loop, and mbedTLS needs more than the default 8 KB of stack
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

namespace platform {

static const uint32_t MAGIC = 0x45534D42;
RTC_NOINIT_ATTR static uint32_t magic, crashes;

static bool isCrash(esp_reset_reason_t r) {
  return r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT || r == ESP_RST_WDT;
}

bool crashedRepeatedly() {
  if (magic != MAGIC) {
    magic = MAGIC;
    crashes = 0;
  }
  crashes = isCrash(esp_reset_reason()) ? crashes + 1 : 0;
  return crashes >= 3;
}

void ranStable() { crashes = 0; }

void addStatus(JsonDocument &doc) {
  // in the order of esp_reset_reason_t
  static const char *const REASON[] = {"Unknown",       "Power on", "External reset", "Restart",
                                       "Crash",         "Interrupt watchdog", "Task watchdog", "Watchdog",
                                       "Deep sleep",    "Brownout", "SDIO reset"};
  esp_reset_reason_t r = esp_reset_reason();
  doc["heap"] = ESP.getFreeHeap();
  doc["heap_frag"] = ESP.getHeapFragmentation();
  doc["heap_min"] = ESP.getMinFreeHeap();
  doc["heap_psram"] = ESP.getFreePsram();
  doc["reset_reason"] = REASON[(unsigned)r < sizeof(REASON) / sizeof(REASON[0]) ? r : 0];
}

}  // namespace platform
