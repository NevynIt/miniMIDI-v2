#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
test ! -e /tmp/minimidi-watch-20261219/STOP
source r118/flags.sh
g++ "${flags[@]}" -g -O1 -no-pie -fsanitize=address,undefined -fno-omit-frame-pointer r118/faults.cpp "${engine[@]}" -o "$b/faults"
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 "$b/faults" |tee "$b/faults.txt"
