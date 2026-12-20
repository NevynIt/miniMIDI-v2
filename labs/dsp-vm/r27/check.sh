#!/usr/bin/env bash
# From the checked-out lab or extracted evidence package.
set -euo pipefail
cd "$(dirname "$0")/.."
source r27/flags.sh
stop=/tmp/minimidi-watch-20261219/STOP
test ! -e "$stop"
bash r27/build.sh
if [[ ${SANITIZE:-0} == 1 ]]; then
    c++ "${flags[@]}" -g -O1 -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all \
       r27/perform.cpp "${sources[@]}" -o "$b"/sanitized
    "$b"/sanitized --test
fi
test ! -e "$stop"
python3 -B r27/verify.py
for name in comparison events trace patches; do cmp "$b/results/$name.csv" "r27/results/$name.csv"; done
if [[ ${CHECK_ARM:-0} == 1 ]]; then
    bash r27/footprint.sh | tee "$b/results/arm.txt"
    cmp "$b/results/arm.txt" r27/results/arm.txt
fi
if [[ ${NATIVE_ONLY:-0} == 0 ]]; then
    test ! -e "$stop"
    node r27/parity.cjs
    python3 -B r27/page.py
    if [[ ${BROWSER:-0} == 1 ]]; then node r27/browser.cjs; fi
fi
if [[ ${TIMING:-0} == 1 ]]; then
    test ! -e "$stop"
    c++ "${flags[@]}" -O2 r27/timing.cpp "${sources[@]}" -o "$b"/timing
    "$b"/timing | tee "$b/results/host.csv"
fi
