#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
test ! -e /tmp/minimidi-watch-20261219/STOP
source r118/flags.sh
lua="$b/lua-5.4.8/src"
g++ "${flags[@]}" -O3 -I"$lua" r118/bench.cpp "${engine[@]}" "$lua/liblua.a" -lm -o "$b/bench"
"$b/bench" |tee "$b/bench.txt"
