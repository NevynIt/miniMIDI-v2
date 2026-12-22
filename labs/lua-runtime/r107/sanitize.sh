#!/usr/bin/env bash
# Run after the producer comparison in check.sh.
set -euo pipefail
cd "$(dirname "$0")/.."
test ! -e /tmp/minimidi-watch-20261219/STOP
source r107/flags.sh
g++ "${flags[@]}" -g -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -no-pie \
  r107/check.cpp "${engine[@]}" -o "$b/safe"
test ! -e /tmp/minimidi-watch-20261219/STOP
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 "$b/safe" >"$b/sanitized.csv"
cmp r107/attacks.csv "$b/sanitized.csv"
