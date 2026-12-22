#!/usr/bin/env bash
# Run after build.sh to check the same reference render with instrumentation.
set -euo pipefail
cd "$(dirname "$0")/.."
test ! -e /tmp/minimidi-watch-20261219/STOP
source r129/flags.sh
g++ "${flags[@]}" -g -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -no-pie \
  r129/check.cpp "${engine[@]}" -o "$b/safe"
test ! -e /tmp/minimidi-watch-20261219/STOP
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 "$b/safe" >"$b/sanitized.txt"
cmp r129/results/report.txt "$b/sanitized.txt"
cmp r129/results/trace.csv "$b/trace.csv"
