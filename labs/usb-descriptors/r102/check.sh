#!/usr/bin/env bash
# Offline only. Does not launch any operator command or open a serial port.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
guard() { test ! -e "$stop" && test ! -L "$stop"; }
guard
b=build/r102
bash r102/build.sh
python3 -B r102/rig.py check
python3 -B r102/analyze.py --header "$b/timings.inc" | diff -u r102/results/summary.txt -
python3 -B r102/verify.py prepare
guard
cxx=(g++ -std=c++17 -Wall -Wextra -Werror -I"$b" r102/test.cpp r102/web.cpp)
"${cxx[@]}" -O2 -o "$b/test"
"$b/test" > "$b/native.txt"
"${cxx[@]}" -g -O1 -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all -o "$b/san"
"$b/san" | cmp - "$b/native.txt"
echo 'Pinned APC Live pad map and packets, pressure, session loss, sanitized/native replay match.'
guard
make --no-print-directory web > "$b/web-build.log" 2>&1 || { tail -12 "$b/web-build.log"; exit 1; }
python3 -B r102/verify.py
if [[ -n ${1:-} ]]; then
    guard
    export PLAYWRIGHT_BROWSERS_PATH=${PLAYWRIGHT_BROWSERS_PATH:-/opt/playwright}
    "${PLAYWRIGHT_PYTHON:-/opt/browser-venv/bin/python}" -B r102/page.py "$1"
fi
guard
