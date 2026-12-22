#!/usr/bin/env bash
# R127 only. This test never passes --panel or opens an audio device.
set -euo pipefail
ulimit -c 0
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
guard() { test ! -e "$stop" && test ! -L "$stop" || exit 1; }
guard
b=build/r127
bash r127/build.sh
python3 -B r127/budget.py
guard
cxx=(g++ -std=c++17 -I"$b/r120" -Wall -Wextra -Werror)
"${cxx[@]}" -O2 "$b/r120/vectors.cpp" -o "$b/vector"
"$b/vector" "$b/signed.bin"
cmp "$b/signed.bin" "$b/r120/results/signed.bin"
echo "R120 a651c54991da · signed wire fixture matched all 3072 bytes"
"${cxx[@]}" -O3 r127/check.cpp -o "$b/check"
timeout 90s "$b/check"
guard
"${cxx[@]}" -O1 -g -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all r127/check.cpp -o "$b/check-san"
timeout 45s "$b/check-san" 4000 >"$b/sanitized.txt"
echo "Portable ASan/UBSan · 25 short paired cases passed"
guard
bash r127/usb.sh
guard
python3 -B r127/clients.py
out=$(mktemp -d "$b/runner-XXXXXX")
trap 'rm -rf -- "$out"' EXIT
python3 -B r127/pair.py 201 straight midi --cut --dir "$out"
python3 -B r127/pair.py 202 swap both --dir "$out"
python3 -B r127/compare.py --separate-hosts "$out/202"
guard
"${cxx[@]}" -O2 r127/{web,web-test}.cpp -o "$b/web-test"
"$b/web-test" > "$b/web-native.txt"
make --no-print-directory web >"$b/webbuild.log" 2>&1 || { tail -12 "$b/webbuild.log"; exit 1; }
if [[ -n ${1:-} ]]; then
    guard
    export PLAYWRIGHT_BROWSERS_PATH=${PLAYWRIGHT_BROWSERS_PATH:-/opt/playwright}
    "${PLAYWRIGHT_PYTHON:-/opt/browser-venv/bin/python}" -B r127/page.py "$1"
fi
guard
