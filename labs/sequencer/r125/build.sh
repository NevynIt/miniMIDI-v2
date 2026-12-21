#!/usr/bin/env bash
# All inputs are finished local lab snapshots. Only build/ receives materialized files.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
test ! -e "$stop" && test ! -L "$stop" || exit 1
export PATH="$PATH:/opt/emsdk/upstream/emscripten"
b=build/r125
player=build/r106/r105
apc="$player/apc-emulator"
mkdir -p "$b"/{r104,r105,mini}
if [[ "$*" != quick || ! -f "$player/pinned" ]]; then bash r106/pin.sh r105; fi
test "$(cat "$player/pinned")" = 64061fdd9210dfe88fb06931cbe32bf4b68a3c8a
git show 2108a8d2c362fe6fe02c0d2c96c4b88bdf3174ba:labs/stack-boot/r104/halo.hpp >"$b/r104/halo.hpp"
git show 64061fdd9210dfe88fb06931cbe32bf4b68a3c8a:labs/apc-emulator/r105/answer.hpp >"$b/r105/answer.hpp"
git show 7fedc261542f8c77892100a190e8be594f8a26d3:labs/sequencer/r106/rehearsal.hpp >"$b/rehearsal.hpp"
git show 7f36d6c67f238d5bdb0a2c413a4a8496eab6c991:labs/sequencer/include/mini/memory.hpp >"$b/mini/memory.hpp"
cmp "$b/rehearsal.hpp" r106/rehearsal.hpp
cmp "$b/mini/memory.hpp" include/mini/memory.hpp
flags=(-std=c++20 -Wall -Wextra -Werror -fno-exceptions -fno-rtti
       -Iinclude -I"$b" -I"$apc" -I"$apc/build/r101" -I"$apc/performance" -I"$player/patchbay/include"
       -DAPC_LIVE_SAMPLES=1 -DAPC_R105=1 -DPATCHBAY_FIXED16=1)
files=(r125/render.cpp src/{editor,player,transport,record}.cpp "$player/patchbay/src/engine.cpp")
if [[ "$*" == sanitize ]]; then
  g++ "${flags[@]}" -g -O1 -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all \
      -fno-omit-frame-pointer "${files[@]}" -o "$b/sanitize"
  exit
fi
g++ "${flags[@]}" -O2 "${files[@]}" -o "$b/run"
if [[ "$*" == quick ]]; then exit; fi
em++ "${flags[@]}" -O3 "${files[@]}" --no-entry -sMODULARIZE=1 -sEXPORT_NAME=createAnswer \
  -sFILESYSTEM=0 -sSINGLE_FILE=1 -sENVIRONMENT=web,node -sSTACK_SIZE=524288 \
  -sEXPORTED_RUNTIME_METHODS=UTF8ToString,HEAP16 -sASSERTIONS=1 -o "$b/answer.js"
# Compile the single-graph consumer separately from all host log/PCM buffers.
g++ "${flags[@]}" -Os r125/portable.cpp "${files[@]:1}" -o "$b/portable"
"$b/portable"
for cpu in cortex-m33 cortex-m0plus; do
  arm-none-eabi-g++ -mcpu="$cpu" -mthumb -mfloat-abi=soft "${flags[@]}" -Os \
    -ffunction-sections -fdata-sections -c r125/portable.cpp -o "$b/$cpu.o"
  arm-none-eabi-size "$b/$cpu.o"
  arm-none-eabi-nm -C -S "$b/$cpu.o" | grep -E ' [bBdD] '
done
