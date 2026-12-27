// What differs between the chips and can't be hidden behind a common library: restarts after a
// crash and memory. One implementation per chip in platform/<chip>/.
#pragma once
#include <ArduinoJson.h>

namespace platform {

// Counts restarts after a crash in memory that survives them. Call once at start-up. From the
// third in a row on it returns true: start only what an update needs.
bool crashedRepeatedly();
void ranStable();  // resets the counter

// Memory, reason of the last restart and, after a crash, where it happened (for /api/status)
void addStatus(JsonDocument &doc);

}  // namespace platform
