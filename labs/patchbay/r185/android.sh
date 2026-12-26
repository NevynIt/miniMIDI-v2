#!/bin/bash
set -euo pipefail
mkdir android
git -C /workspace/miniMIDI-v2 archive 121a2e1a6ea77d1d3e49c4926d4a2a26d7cf8838:labs/android/r170 | tar xf - -C android
cd android
source env.sh
apk=/mnt/data/R176/miniMIDI-Crossing-1.5.apk
apksigner verify --print-certs "$apk"
zipalign -c -P 16 4 "$apk"
mkdir -p assets
bash host.sh
bash mobile-test.sh
bash native.sh arm64-v8a
unzip -p "$apk" lib/arm64-v8a/libcrossing.so | cmp - out/lib/arm64-v8a/libcrossing.so
echo "ARM64 native library matches signed Android 1.5"
unzip -p "$apk" assets/index.html >assets/index.html
sed "s/playwright-core/playwright/;s/'--no-sandbox'/'--mute-audio','--disable-audio-output','--disable-background-networking'/" touch-test.cjs >muted.cjs
CHROME=/opt/playwright/chromium-1161/chrome-linux/chrome node muted.cjs
