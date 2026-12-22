#!/bin/bash
set -euo pipefail
src=$(cd "$(dirname "$0")" && pwd)
root=$PWD
(
 cd R170
 source env.sh
 for abi in x86_64 arm64-v8a; do
   apk="out/Crossing-$abi.apk"
   apksigner verify --verbose "$apk"
   zipalign -c -P 16 4 "$apk"
   bash native.sh "$abi"
   unzip -p "$apk" "lib/$abi/libcrossing.so" | cmp - "out/lib/$abi/libcrossing.so"
   echo "$abi NDK rebuild identical to signed library"
 done
 python3 verify.py
 javac --release 8 -cp out/host -d out/host "$src/Follow.java"
 cd out/host
 java -Xcheck:jni -Djava.library.path=. org.minimidi.crossing.Follow >"$root/snapshots.jsonl"
)
# Open the actual AVD export in the packaged Linux player, not a local replacement.
arch=armhf
(
 cd R169
 base=$PWD/inputs/R164 hat=$PWD/inputs/R162
 source env.sh
 tar -xzf crossing-armhf.tar.gz
 cd build/armhf/build
 python3 -B "$root/R169/exchange.py" change "$root/R170/out/android/After.mmp" "${qemu[@]}" "$root/R169/crossing-armhf/crossing"
)
cp R169/build/armhf/build/LinuxReturn.mmp R170/out/host/Return.mmp
cmp R170/out/host/Return.mmp R164/reference/Return.mmp
(
 cd R170
 source env.sh
 cd out/host
 java -Xcheck:jni -Djava.library.path=. org.minimidi.crossing.Probe reopen
 cmp Reopened.mmp ../android/Reopened.mmp
)
echo "Android AVD export → packaged armhf under QEMU → Android host JNI. Reopened project equals AVD undo save."
