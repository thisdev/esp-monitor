#!/usr/bin/env bash
# Builds release binaries without include/secrets.h and checks that none of its values ended up
# in them. Output in release/: <board>-firmware.bin (also the update), smalltv-ultra-installer.bin and
# waveshare-amoled-18-usb.bin (first install)
set -euo pipefail
cd "$(dirname "$0")/.."

export PLATFORMIO_BUILD_FLAGS="-D NO_SECRETS"
ENVS=(-e installer -e smalltv-ultra -e waveshare-amoled-18)
pio run "${ENVS[@]}" -t clean >/dev/null
pio run "${ENVS[@]}"
mkdir -p release
cp .pio/build/installer/firmware.bin release/smalltv-ultra-installer.bin
cp .pio/build/smalltv-ultra/firmware.bin release/smalltv-ultra-firmware.bin
# For the first install over USB: one file with bootloader, partition table and firmware
W=.pio/build/waveshare-amoled-18
cp $W/firmware.bin release/waveshare-amoled-18-firmware.bin
pio pkg exec -p tool-esptoolpy -- esptool.py --chip esp32s3 merge_bin -o release/waveshare-amoled-18-usb.bin \
  0x0 $W/bootloader.bin 0x8000 $W/partitions.bin 0x10000 $W/firmware.bin

# every quoted value from secrets.h must be absent from the binaries (values are never printed)
if [[ -f include/secrets.h ]]; then
  sed -nE 's/^#define [A-Z_]+ "(.+)"$/\1/p' include/secrets.h | while IFS= read -r v; do
    [[ ${#v} -lt 4 || "$v" == "admin" ]] && continue
    if grep -qaF -- "$v" release/*.bin; then
      echo "A value from include/secrets.h is in a release binary. Aborting."
      rm -rf release
      exit 1
    fi
  done
fi
unset PLATFORMIO_BUILD_FLAGS
ls -l release
echo "Release binaries contain no values from include/secrets.h."
