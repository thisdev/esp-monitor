#!/usr/bin/env bash
# Uploads a firmware over Wi-Fi: every install on the SmallTV-Ultra (it has no USB-serial chip),
# updates on the other boards.
#   ./scripts/ota-upload.sh [firmware.bin]
# Environment:
#   ESP_HOST  device address (default: esp-monitor.local; the stock firmware has no mDNS,
#             so use its IP address for the first install)
#   ESP_PASS  admin password, if it was changed in the web interface
#   FORCE=1   skip the device check
# The admin password set at build time is read from include/secrets.h, if present.
set -euo pipefail

cd "$(dirname "$0")/.."
HOST="${ESP_HOST:-esp-monitor.local}"
BIN="${1:-.pio/build/smalltv-ultra/firmware.bin}"
STOCK_MAX=480000   # the stock firmware keeps itself while writing the new image

[[ -f "$BIN" ]] || { echo "Firmware not found: $BIN (run 'pio run' first)"; exit 1; }
SIZE=$(wc -c < "$BIN" | tr -d ' ')
echo "Firmware: $BIN ($SIZE bytes)"

AUTH=()
if [[ -f include/secrets.h ]]; then
  U=$(sed -n 's/^#define OTA_USER "\(.*\)"/\1/p' include/secrets.h)
  P=$(sed -n 's/^#define OTA_PASS "\(.*\)"/\1/p' include/secrets.h)
  [[ -n "$U" && -n "$P" ]] && AUTH=(-u "$U:$P")
fi
[[ -n "${ESP_PASS:-}" ]] && AUTH=(-u "admin:$ESP_PASS")

# What runs on the device: esp-monitor, the installer, or the stock firmware?
STATUS=$(curl -s -m 5 ${AUTH[@]+"${AUTH[@]}"} "http://$HOST/api/status" || true)
if [[ "$STATUS" == *'"m":"esp-monitor'* ]]; then
  field() { python3 -c 'import json,sys;print(json.loads(sys.argv[1]).get(sys.argv[2],""))' "$STATUS" "$1"; }
  echo "Device runs $(field m) $(field fw)"
  # Which board the file is for (see src/boards/board.h). The installer has no mark.
  FOR=$(LC_ALL=C grep -aoE 'esp-monitor:board=[a-z0-9-]+' "$BIN" | head -1 | cut -d= -f2 || true)
  BOARD=$(field board)
  BOARD=${BOARD:-smalltv-ultra}   # up to 0.5.1 there was only this one
  if [[ -n "$FOR" && "$FOR" != "$BOARD" ]]; then
    echo "This firmware is for $FOR, but the device at $HOST is a $BOARD."; exit 1
  fi
  FREE=$(field free_sketch)
  (( SIZE <= FREE )) || { echo "Too large: $SIZE > free space $FREE"; exit 1; }
else
  MODEL=$(curl -s -m 5 "http://$HOST/v.json" || true)
  echo "Device reports: ${MODEL:-no answer}"
  if [[ "${FORCE:-0}" != 1 && "$MODEL" != *'"SmallTV-Ultra"'* ]]; then
    echo "No SmallTV-Ultra found at $HOST. Check ESP_HOST (or FORCE=1 to skip this check)."; exit 1
  fi
  if (( SIZE > STOCK_MAX )); then
    echo "Too large to install from the stock firmware ($SIZE > $STOCK_MAX bytes)."
    echo "Install the installer first: pio run -e installer -t upload (see docs/flashing.md)"; exit 1
  fi
fi

echo "Uploading to http://$HOST/update …"
RESP=$(curl -s -m 120 ${AUTH[@]+"${AUTH[@]}"} -F "firmware=@$BIN" "http://$HOST/update")
echo "$RESP" | sed -e 's/<[^>]*>//g' | tr -s ' \n' | head -c 400; echo
[[ "$RESP" == *"Update Success"* ]] || { echo "Upload failed."; exit 1; }
echo "Done, the device restarts."
