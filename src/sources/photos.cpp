#include "sources/photos.h"

#include <LittleFS.h>

bool fsOk = false;

static bool isPhoto(Dir &d) { return d.fileName().endsWith(".rgb") && d.fileSize() == PHOTO_BYTES; }

int photoCount() {
  if (!fsOk) return 0;
  int n = 0;
  Dir d = LittleFS.openDir("/photos");
  while (d.next())
    if (isPhoto(d)) n++;
  return n;
}

String photoPath(int index) {
  if (!fsOk) return "";
  int i = 0;
  Dir d = LittleFS.openDir("/photos");
  while (d.next())
    if (isPhoto(d) && i++ == index) return "/photos/" + d.fileName();
  return "";
}
