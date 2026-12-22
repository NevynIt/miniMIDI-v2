#!/bin/bash
set -euo pipefail
stop=/tmp/minimidi-watch-20261219/STOP
[[ ! -e "$stop" && ! -L "$stop" ]] || exit 97
cd "$(dirname "$0")"
export PYTHONDONTWRITEBYTECODE=1
export PATH="$PATH:/opt/emsdk/upstream/emscripten"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
: "${PICO_SDK_PATH:=/opt/pico-sdk}"
export PICO_SDK_PATH
cmake -S ../r34 -B "$tmp" -G Ninja -DPICO_BOARD=pico -DCMAKE_BUILD_TYPE=Release \
 -DPICO_TINYUSB_PATH="${PICO_TINYUSB_PATH:-/workspace/labs/probe-hub/labs/probe-hub/build/tinyusb-next}"
ff="$tmp/readonly"
emcc -Oz -c "$ff/ff.c" -o "$tmp/ff.o"
emcc -Oz -c "$ff/ffunicode.c" -o "$tmp/uni.o"
em++ -Oz -std=c++17 -I"$ff" engine.cpp "$tmp/ff.o" "$tmp/uni.o" --no-entry \
 -sSTANDALONE_WASM -sFILESYSTEM=0 -sEXPORTED_FUNCTIONS=_durations,_history,_replay,_wire,_disk,_snapshot -o "$tmp/player.wasm"
# R34 measured this Studio revision. Build it in isolation so edits in the
# USB Descriptors worktree cannot change the comparison or the download.
git -C ../../.. archive 8919e898757d6eca80369ea55b2459eecb606bdf LICENSE labs/usb-descriptors | tar -xf - -C "$tmp"
usb="$tmp/labs/usb-descriptors"
g++ -std=c++20 -O2 -I"$usb/studio/parts" -I"$usb/ensemble/sequencer/include" usb_score.cpp \
  "$usb"/ensemble/sequencer/src/{transport,player,record,editor}.cpp -o "$tmp/usb-score"
if [[ -z "${STUDIO_DIR:-}" ]]; then
  make -C "$tmp/labs/usb-descriptors" studio-pack
  STUDIO_DIR="$tmp/labs/usb-descriptors/build/studio"
fi
python3 ../r34/pack.py "$STUDIO_DIR" "$tmp/kit"
python3 ../r34/image.py "$tmp/kit/1" "$tmp/kit/2"
bash ../r65/build.sh "$tmp"
python3 ../r65/rehearse.py "$tmp/r65"
cmp "$tmp/r65/results.json" ../r65/results.json
node ../r65/parity.cjs "$tmp/r65"
cmp "$tmp/r65/replay.jsonl" ../r65/replay.jsonl
bash ../r91/test.sh "$tmp"
cmp "$tmp/r91/results.json" ../r91/results.json
[[ ! -e "$stop" && ! -L "$stop" ]] || exit 97
bash ../r114/web.sh "$tmp"
bash ../r121/web.sh "$tmp"
bash ../r138/web.sh "$tmp"
bash ../r140/web.sh "$tmp"
mkdir -p "$tmp/r103/source"
git -C ../../.. archive afd6c8664313 labs/mmedia/r98/stage | tar -xf - -C "$tmp/r103/source"
python3 ../usb-bank/pack.py "$tmp/r103" "$PICO_SDK_PATH"
[[ ! -e "$stop" && ! -L "$stop" ]] || exit 97
python3 build.py "$tmp"
