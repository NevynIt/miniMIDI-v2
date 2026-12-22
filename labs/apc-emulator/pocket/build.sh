#!/bin/bash
set -euo pipefail
source "$(dirname "$0")/env.sh"
umask 077
case "${1:-arm64}" in
    arm64) PLATFORM=arm64; ABI=arm64-v8a; TRIPLE=aarch64 ;;
    x86_64) PLATFORM=x86_64; ABI=x86_64; TRIPLE=x86_64 ;;
    *) echo "Use ./build.sh [arm64|x86_64]" >&2; exit 1 ;;
esac
mkdir -p out/lib/"$ABI" out/dex
rm -rf out/classes
mkdir out/classes
SO=lib/$ABI/libminimidi.so
native "$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/$TRIPLE-linux-android26-clang++" \
    -static-libstdc++ -Wl,-z,max-page-size=16384,-soname,libminimidi.so -s -o "$ROOT/out/$SO"
javac --release 8 -cp "$ANDROID_JAR" -d out/classes app/*.java
d8 --min-api 26 --lib "$ANDROID_JAR" --output out/dex out/classes/org/minimidi/portable/*.class
aapt2 compile --dir app/res -o out/res.zip
aapt2 link -I "$ANDROID_JAR" -A app/assets --manifest app/AndroidManifest.xml -o out/base.apk out/res.zip
(cd out && zip -q -0 base.apk "$SO" && zip -q -j base.apk dex/classes.dex)
zipalign -f -P 16 4 out/base.apk out/aligned.apk
KEY="${KEY:-$HOME/.minimidi-portable-test.p12}"
if ! test -f "$KEY"; then
    keytool -genkeypair -keystore "$KEY" -alias minimidi-test -keyalg RSA -keysize 3072 \
        -storepass android -validity 3650 -dname "CN=miniMIDI local test"
fi
APK=out/miniMIDI-$PLATFORM-test.apk
apksigner sign --ks "$KEY" --ks-pass pass:android --v4-signing-enabled false --out "$APK" out/aligned.apk
apksigner verify --verbose --print-certs "$APK"
zipalign -c -P 16 -v 4 "$APK"
aapt2 dump badging "$APK" | grep -E '^(package:|minSdkVersion|targetSdkVersion|native-code|launchable-activity)'
aapt2 dump permissions "$APK" | tee out/permissions.txt
if grep -q 'uses-permission' out/permissions.txt; then exit 1; fi
readelf -Wl "out/$SO" | awk '/LOAD/{print; n++; if($NF!="0x4000") exit 1}END{if(!n)exit 1}'
sha256sum "$APK"
