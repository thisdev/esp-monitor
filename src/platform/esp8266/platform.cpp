#include "platform/platform.h"

#include <Arduino.h>
#include <umm_malloc/umm_heap_select.h>
#include <user_interface.h>

// RTC user memory (in blocks of 4 bytes): 0 boot counter, 2 header and 4 … 51 stack of a crash
struct RtcBoot {
  uint32_t magic;
  uint32_t count;
};
static const uint32_t RTC_MAGIC = 0x45534D42;
static const uint32_t CRASH_MAGIC = 0x43525348;

static bool wasCrash() {
  uint32_t r = ESP.getResetInfoPtr()->reason;
  return r == REASON_EXCEPTION_RST || r == REASON_SOFT_WDT_RST || r == REASON_WDT_RST;
}

// On a crash, save code addresses from the stack to RTC memory, so they can be read from
// /api/status without a serial console (decode them with xtensa-lx106-elf-addr2line).
extern "C" void custom_crash_callback(struct rst_info *, uint32_t stack, uint32_t stack_end) {
  uint32_t buf[48];
  uint32_t n = 0;
  for (uint32_t p = stack; p < stack_end && n < 48; p += 4) {
    uint32_t v = *(uint32_t *)p;
    if (v >= 0x40200000 && v < 0x40400000) buf[n++] = v;
  }
  uint32_t hdr[2] = {CRASH_MAGIC, n};
  ESP.rtcUserMemoryWrite(2, hdr, sizeof(hdr));
  ESP.rtcUserMemoryWrite(4, buf, n * 4);
}

namespace platform {

bool crashedRepeatedly() {
  RtcBoot b;
  ESP.rtcUserMemoryRead(0, (uint32_t *)&b, sizeof(b));
  if (b.magic != RTC_MAGIC) b = {RTC_MAGIC, 0};
  b.count = wasCrash() ? b.count + 1 : 0;
  ESP.rtcUserMemoryWrite(0, (uint32_t *)&b, sizeof(b));
  return b.count >= 3;
}

void ranStable() {
  RtcBoot b = {RTC_MAGIC, 0};
  ESP.rtcUserMemoryWrite(0, (uint32_t *)&b, sizeof(b));
}

void addStatus(JsonDocument &doc) {
  doc["heap"] = ESP.getFreeHeap();
  doc["heap_frag"] = ESP.getHeapFragmentation();
#ifdef MMU_IRAM_HEAP
  {
    HeapSelectIram iram;
    doc["heap_iram"] = ESP.getFreeHeap();
  }
#endif
  doc["reset_reason"] = ESP.getResetReason();
  if (!wasCrash()) return;
  rst_info *ri = ESP.getResetInfoPtr();
  JsonObject e = doc["crash"].to<JsonObject>();
  char h[12];
  e["cause"] = ri->exccause;
  snprintf(h, sizeof(h), "0x%08x", ri->epc1);
  e["epc1"] = h;
  snprintf(h, sizeof(h), "0x%08x", ri->excvaddr);
  e["excvaddr"] = h;
  snprintf(h, sizeof(h), "0x%08x", ri->depc);
  e["depc"] = h;
  uint32_t hdr[2];
  ESP.rtcUserMemoryRead(2, hdr, sizeof(hdr));
  if (hdr[0] == CRASH_MAGIC && hdr[1] <= 48) {
    uint32_t buf[48];
    ESP.rtcUserMemoryRead(4, buf, hdr[1] * 4);
    JsonArray st = e["stack"].to<JsonArray>();
    for (uint32_t i = 0; i < hdr[1]; i++) {
      snprintf(h, sizeof(h), "0x%08x", buf[i]);
      st.add(h);
    }
  }
}

}  // namespace platform
