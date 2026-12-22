#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
source env.sh
[[ ${ANDROID_SERIAL:-} == emulator-* ]] || exit 1
[[ $(adb shell getprop ro.kernel.qemu | tr -d '\r') == 1 ]] || exit 1
mkdir -p out/{probe,android}
javac --release 8 -d out/probe src/Engine.java Probe.java
d8 --min-api 26 --lib "$JAR" --output out/probe.jar out/probe/org/minimidi/crossing/*.class
d=$(adb shell 'mktemp -d /data/local/tmp/crossing.XXXXXXXX'|tr -d '\r')
[[ $d == /data/local/tmp/crossing.* ]] || exit 1
trap 'adb shell "rm -r $d"' EXIT
adb push out/probe.jar out/lib/x86_64/libcrossing.so deps/reference/{Crossing.mmp,Wood.wav} deps/Full.mmp "$d/" >/dev/null
run="cd $d && CLASSPATH=$d/probe.jar LD_LIBRARY_PATH=$d app_process / org.minimidi.crossing.Probe"
adb shell "$run"
for f in events.bin take.pcm After.mmp Live.mmp;do adb pull "$d/$f" out/android/ >/dev/null;done
(cd out/android && sed -n 's|  build/|  |p' ../../deps/results/baseline.sha256|sha256sum -c)
node exchange.cjs out/android
adb push out/android/Return.mmp "$d/" >/dev/null
adb shell "$run return"
adb pull "$d/Reopened.mmp" out/android/ >/dev/null
sha256sum out/android/*
