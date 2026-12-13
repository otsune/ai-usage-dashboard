#!/usr/bin/env bash
# Build in a separate directory. The SDK checkout is only read.
set -euo pipefail
umask 077
src=$(cd "$(dirname "$0")" && pwd)
sdk=${1:?Pass a Muse Gadget SDK git checkout}
out=${2:?Pass a new output directory}
rev=6a1630e38ee1444b648beea70b02a2ef10bc9ac1
config=${3:-"$src/reader.h"}
test -f "$config" || { echo "Copy reader.example.h to reader.h and configure MQTT first." >&2; exit 1; }
mkdir -p "$out"
mkdir "$out/sdk"
git -C "$sdk" archive "$rev" esp32 xplat protocols avatar_pixel | tar -C "$out/sdk" -xf -
cp "$config" "$out/sdk/esp32/main/reader.h"
cd "$out/sdk"
git apply "$src/board/jc4880.patch"
cd esp32
cp "$src/board/board_guition_jc4880.c" components/muse/boards/
cp "$src/board/sdkconfig.muse-guition-jc4880" devices/
sed -i '/^dependencies:/a\  espressif/mqtt: "^1.0.0"' main/idf_component.yml
cp "$src/view.h" "$src/icons.h" main/
cp "$src/dashboard.c" main/main.c
idf.py -B build -D SDKCONFIG=build/sdkconfig \
    -D 'SDKCONFIG_DEFAULTS=sdkconfig.defaults;devices/sdkconfig.muse;devices/sdkconfig.muse-guition-jc4880' \
    -D IDF_TARGET=esp32p4 build
cp build/muse-gadget.bin ../../dashboard.bin
sha256sum ../../dashboard.bin
