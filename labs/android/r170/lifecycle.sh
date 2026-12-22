#!/bin/bash
# Follow session.sh after recalling A in Files. Keep the saved startup copy
# independent by loading the factory project and saving A again.
set -euo pipefail
cd "$(dirname "$0")"
[[ ${ANDROID_SERIAL:-} == emulator-* && $(adb shell getprop ro.kernel.qemu|tr -d '\r') == 1 ]]
tap(){ adb shell input tap "$1" "$2"; sleep 2; }
tap 533 516
adb exec-out screencap -p >out/ui/boot.png
tap 160 516
tap 241 435
adb shell am force-stop org.minimidi.crossing
adb shell am start -W -n org.minimidi.crossing/.Main
sleep 7
adb exec-out screencap -p >out/ui/restart.png
adb shell dumpsys activity service org.minimidi.crossing/.Audio || true
tap 622 81
adb shell dumpsys activity service org.minimidi.crossing/.Audio
adb shell input keyevent 3
sleep 4
adb shell dumpsys activity service org.minimidi.crossing/.Audio || true
adb shell am start -W -n org.minimidi.crossing/.Main
sleep 3
adb exec-out screencap -p >out/ui/resumed.png
