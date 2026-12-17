#!/usr/bin/env bash
# Builds a release firmware (no development WiFi inside) and publishes it as a
# GitHub release that every display picks up within a day (or from Setup >
# Check for update).
#
#   tools/release.sh 1.0.1 "What changed"
#
# The version must match FW_VERSION in f1desk/AppConfig.h.
set -euo pipefail
cd "$(dirname "$0")/.."
VER="${1:?version, e.g. 1.0.1}"
NOTES="${2:-}"
grep -q "#define FW_VERSION \"$VER\"" f1desk/AppConfig.h || { echo "FW_VERSION in f1desk/AppConfig.h is not $VER"; exit 1; }
git diff --quiet HEAD -- f1desk || { echo "Commit f1desk/ first"; exit 1; }

FQBN="esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default"
OUT="$(mktemp -d)"
arduino-cli compile --fqbn "$FQBN" --build-path "$OUT/build" \
  --build-property "compiler.cpp.extra_flags=-DF1DESK_NO_SECRETS" f1desk
cp "$OUT/build/f1desk.ino.bin" "$OUT/f1desk.bin"
printf '%s\n' "$VER" > "$OUT/version.txt"

# never publish the development WiFi
if [ -f f1desk/secrets.h ]; then
  SSID=$(sed -n 's/.*WIFI_SSID\[\] *= *"\(.*\)".*/\1/p' f1desk/secrets.h)
  PASS=$(sed -n 's/.*WIFI_PASSWORD\[\] *= *"\(.*\)".*/\1/p' f1desk/secrets.h)
  for s in "$SSID" "$PASS"; do
    if [ -n "$s" ] && [ "$s" != "YOUR_NETWORK" ] && [ "$s" != "YOUR_PASSWORD" ] && grep -qaF "$s" "$OUT/f1desk.bin"; then
      echo "The release binary contains the development WiFi: aborting"; exit 1
    fi
  done
fi

gh release create "v$VER" "$OUT/f1desk.bin" "$OUT/version.txt" --title "v$VER" --notes "$NOTES"
echo "Released v$VER"
