#!/usr/bin/env bash
# Builds a release firmware (no development WiFi inside) and publishes it as a
# GitHub release that every display picks up within a day (or from Setup >
# Check for update).
#
#   tools/release.sh 1.0.1 "What changed"
#
# Builds into build/release (cached between releases; BUILD_DIR overrides it).
# The version must match FW_VERSION in f1desk/AppConfig.h.
set -euo pipefail
cd "$(dirname "$0")/.."
VER="${1:?version, e.g. 1.0.1}"
NOTES="${2:-}"
grep -q "#define FW_VERSION \"$VER\"" f1desk/AppConfig.h || { echo "FW_VERSION in f1desk/AppConfig.h is not $VER"; exit 1; }
git diff --quiet HEAD -- f1desk || { echo "Commit f1desk/ first"; exit 1; }

FQBN="esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default"
# persistent build folder (git-ignored): only what changed is recompiled
BUILD="${BUILD_DIR:-build/release}"
OUT="$(mktemp -d)"
arduino-cli compile --fqbn "$FQBN" --build-path "$BUILD" \
  --build-property "compiler.cpp.extra_flags=-DF1DESK_NO_SECRETS" f1desk
cp "$BUILD/f1desk.ino.bin" "$OUT/f1desk.bin"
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

# create the release first, then attach the files one at a time (uploading both
# at once has failed with HTTP 422 and rolled the whole release back)
gh release create "v$VER" --title "v$VER" --notes "$NOTES"
gh release upload "v$VER" "$OUT/f1desk.bin"
gh release upload "v$VER" "$OUT/version.txt"
echo "Released v$VER"
# to flash the same build by USB:  arduino-cli upload -p <port> --fqbn "$FQBN" --input-dir "$BUILD"
