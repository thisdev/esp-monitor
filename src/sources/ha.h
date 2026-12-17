#pragma once
#include <Arduino.h>

#include <functional>

#include "core/config.h"

// Home Assistant via its REST API in the local network (GET /api/states/<entity>).
// The token stays on the device; it is never sent anywhere else or returned by the API.

struct HaVal {
  bool valid;      // last read succeeded
  bool missing;    // entity does not exist (404)
  char state[32];
  char unit[16];
  char name[40];   // friendly_name
  char dclass[20]; // device_class
};

struct HaState {
  HaVal v[HA_TILES];
  uint32_t version;   // counts up on every change (screens redraw then)
  uint32_t lastOkMs;  // millis() of the last successful poll
  time_t updated;
  char error[80];
};

extern HaState ha;

void haClear();
bool haPoll();       // read all tiles
bool haStale();      // no successful poll for 3 intervals

// Stream all entities from Home Assistant (for the picker in the web interface).
// Returns the count, or -1 with the error in err.
int haForEachEntity(const std::function<void(const char *id, const char *name, const char *state,
                                             const char *unit)> &fn,
                    String &err);

// Display text of a tile: value, unit, and kind (for the colour)
enum HaKind : uint8_t { HA_PLAIN, HA_ACTIVE, HA_ALERT, HA_UNAVAIL };
HaKind haFormat(const HaVal &v, char *val, size_t valLen, char *unit, size_t unitLen);
const char *haLabel(int tile);  // own label, else friendly_name
