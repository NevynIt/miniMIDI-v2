#!/bin/bash
set -euo pipefail
s=$(cd "$(dirname "$0")";pwd)
t=$PWD
source android/env.sh
javac --release 8 -cp android/out/host -d android/out/host "$s/Recall.java"
(cd android/out/host; java -Djava.library.path=. org.minimidi.crossing.Recall "$t"/R180/build/{armhf,arm64}/build/{AAEEA,Android}.mmp "$t"/R181/rebuilt/{AAEEA,Android}.mmp "$t"/R182/AndroidRoom.mmp)
for f in take.pcm events.bin After.mmp;do
 sha256sum android/out/host/$f
 for p in R178/gold R180/build/{arm64,armhf}/build R181/source/build/r181/base/android/out/host R182/android/out/host;do cmp android/out/host/$f "$p/$f";done
done
cmp R178/Android.mmp R180/build/armhf/build/Android.mmp
cmp R184/CROSS15.BIN R183/R179/CROSS15.BIN
cmp R184/CROSS15.BIN R179/CROSS15.BIN
sha256sum R184/CROSS15.BIN
for file in R178/pack/{*.mmp,Pocket.pcm,GM/TimGM6mb.sf2};do
 unzip -p /mnt/data/R176/*apk "assets/$(basename "$file")" | cmp - "$file"
done
echo "Android gold, two Linux engines, JNI harnesses, media and five bundled projects exact"
