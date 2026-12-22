#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
test ! -e "$stop" && test ! -L "$stop"
b=build/r96
labs=$b/source/labs
apc=$labs/apc-emulator
test -e "$apc/build/live/enabled/via.c" || bash r96/build.sh
make --no-print-directory build/r79/captures.inc
flags=(-Ibuild/r79 -I"$apc/build/live" -I"$apc/performance" -I"$labs/patchbay/include" -I"$labs/sequencer/include" -DPATCHBAY_FIXED16=1)
g++ -std=c++20 -Wall -Wextra -Werror -O1 -g -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all -pthread \
  "${flags[@]}" r96/test.cpp r96/replay.cpp "$labs"/patchbay/src/engine.cpp "$labs"/sequencer/src/{editor,player,transport,record}.cpp -o "$b/test"
timeout 30s "$b/test" | tee "$b/native.log"
bash r96/sim/run.sh
g++ -std=c++20 -Wall -Wextra -Werror -O2 "${flags[@]}" r96/load.cpp "$labs"/patchbay/src/engine.cpp "$labs"/sequencer/src/{editor,player,transport,record}.cpp -o "$b/load"
timeout 20s "$b/load"
