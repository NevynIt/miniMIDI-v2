#!/bin/bash
# Use a fresh -read-only -no-audio Android 9 pocket AVD, 720x1440 @230dpi.
# Both APKs installed, Crossing in foreground at factory start.
set -euo pipefail
cd "$(dirname "$0")"
[[ ${ANDROID_SERIAL:-} == emulator-* && $(adb shell getprop ro.kernel.qemu|tr -d '\r') == 1 ]]
mkdir -p out/ui
tap(){ adb shell input tap "$1" "$2"; sleep 1; }
dump(){ adb shell dumpsys activity service org.minimidi.crossing/.Audio; }
capture(){ sleep 2; adb exec-out screencap -p >"out/ui/$1.png"; }
adb shell dumpsys webviewupdate |head -4
adb shell dumpsys midi |grep 'Crossing'|head -1
capture start
tap 621 81
sleep 2
dump
adb shell input swipe 61 656 61 656 4600 >/dev/null &
touch_pid=$!
sleep 3
adb exec-out screencap -p >out/ui/play.png
wait "$touch_pid"
dump
tap 529 175
tap 36 436
capture ports
adb shell am start -W -n org.minimidi.client/.Client
adb shell input keyevent 223
sleep 10
adb logcat -d -s R170:I |tail -3
dump |tee out/ui/asleep.txt
adb shell dumpsys power |grep -E 'mWakefulness=|miniMIDI:Crossing'
adb shell input keyevent 224
adb shell input keyevent 82
sleep 3
dump
grep -Eq 'interactive=false wake=true .*darkPeak=[1-9][0-9]* darkMidi=[1-9]' out/ui/asleep.txt
tap 300 175
tap 115 784
tap 350 787
adb shell input swipe 274 649 274 649 4300 >/dev/null &
touch_pid=$!
sleep 3
adb exec-out screencap -p >out/ui/p85.png
wait "$touch_pid"
dump
tap 189 174
sleep 3
tap 490 1026
capture apc
dump
adb shell dumpsys meminfo org.minimidi.crossing |grep -E 'Native Heap|Dalvik Heap|TOTAL:'|head -4
tap 267 255
tap 628 81
sleep 2
dump || true
tap 641 178
tap 242 437
capture saved
tap 157 517
tap 548 440
capture recall
adb logcat -d -s chromium:I AndroidRuntime:E|grep -E 'Uncaught|FATAL EXCEPTION' && exit 1
echo 'Session complete. Inspect captures for touch, routing, transport and recall.'
