#!/usr/bin/env bash
# Builds release binaries without include/secrets.h and checks that none of its values ended up
# in them. Output: release/installer.bin, release/firmware.bin
set -euo pipefail
cd "$(dirname "$0")/.."

export PLATFORMIO_BUILD_FLAGS="-D NO_SECRETS"
pio run -e installer -e smalltv-ultra -t clean >/dev/null
pio run -e installer -e smalltv-ultra
mkdir -p release
cp .pio/build/installer/firmware.bin release/installer.bin
cp .pio/build/smalltv-ultra/firmware.bin release/firmware.bin

# every quoted value from secrets.h must be absent from the binaries (values are never printed)
if [[ -f include/secrets.h ]]; then
  sed -nE 's/^#define [A-Z_]+ "(.+)"$/\1/p' include/secrets.h | while IFS= read -r v; do
    [[ ${#v} -lt 4 || "$v" == "admin" ]] && continue
    if grep -qaF -- "$v" release/installer.bin release/firmware.bin; then
      echo "A value from include/secrets.h is in a release binary. Aborting."
      rm -rf release
      exit 1
    fi
  done
fi
unset PLATFORMIO_BUILD_FLAGS
ls -l release
echo "Release binaries contain no values from include/secrets.h."
