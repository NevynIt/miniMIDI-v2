#!/usr/bin/env bash
set -euo pipefail
ulimit -c 0
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
test ! -e "$stop" && test ! -L "$stop" || exit 1
export PATH="$PATH:/opt/emsdk/upstream/emscripten"
b=build/r141
python3 r141/pin.py
flags=(-Iinclude -Ir141 -I"$b" -Ibuild/r25 -I"$b/r24" -std=c++17
       -Wall -Wextra -Werror -fno-exceptions -fno-rtti -ffp-contract=off -fno-fast-math)
src=(r141/engine.cpp src/{editor,player,transport,record}.cpp)
if [[ "$*" == sanitize ]]; then
  g++ "${flags[@]}" -g -O1 -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all \
      -fno-omit-frame-pointer "${src[@]}" -o "$b/sanitize"
  "$b/sanitize" > "$b/sanitize.csv"
  cmp "$b/sanitize.csv" r141/fixtures/report.csv
  exit
fi
g++ "${flags[@]}" -O3 "${src[@]}" -o "$b/run"
"$b/run" > "$b/report.csv" 2> "$b/timing.log" || { cat "$b/timing.log"; exit 1; }
cat "$b/timing.log"
g++ "${flags[@]}" -O3 -DREEL_DEEP "${src[@]}" -o "$b/deep"
"$b/deep" > "$b/deep.csv" 2> "$b/deep.log"
cmp "$b/deep.csv" r141/fixtures/deep.csv
em++ "${flags[@]}" -O3 "${src[@]}" --no-entry -sMODULARIZE=1 -sEXPORT_NAME=createReel \
  -sFILESYSTEM=0 -sSINGLE_FILE=1 -sENVIRONMENT=web,node -sSTACK_SIZE=524288 \
  -sEXPORTED_RUNTIME_METHODS=UTF8ToString,HEAP16 -sASSERTIONS=1 -o "$b/reel.js"
cmp "$b/report.csv" r141/fixtures/report.csv
node r141/check.cjs
if command -v arm-none-eabi-g++ >/dev/null; then
  for mode in normal deep; do
    defs=()
    if [[ $mode == deep ]]; then defs=(-DREEL_DEEP); fi
    obj="$b/m33-$mode"
    arm-none-eabi-g++ "${flags[@]}" "${defs[@]}" -mcpu=cortex-m33 -mthumb -mfpu=fpv5-sp-d16 \
      -mfloat-abi=softfp -Os -fstack-usage -c r141/budget.cpp -o "$obj.o"
    {
      arm-none-eabi-g++ -dumpversion
      arm-none-eabi-nm -S --size-sort --radix=d "$obj.o" | awk '$3=="B"{print $4,$2}'
      sort -rnk2 -t$'\t' "$obj.su" | head -4
    } > "$obj.log"
    cat "$obj.log"
  done
fi
