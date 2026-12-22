#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash r101/build.sh prepare
out=build/r101
flags=(-std=c++20 -O1 -g -I"$out" -I../patchbay/include -I../sequencer/include -DAPC_LIVE_SAMPLES=1 -DPATCHBAY_FIXED16=1 -Wall -Wextra -Werror -fno-exceptions -fno-rtti)
stock=(../patchbay/src/engine.cpp ../sequencer/src/{editor,player,transport,record}.cpp)
g++ "${flags[@]}" -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie r101/test.cpp "${stock[@]}" -o "$out/test"
"$out/test" | tee "$out/test.txt"
g++ "${flags[@]}" -O3 r101/test.cpp "${stock[@]}" -o "$out/release-test"
"$out/release-test" >"$out/release.txt"
cmp "$out/test.txt" "$out/release.txt"
