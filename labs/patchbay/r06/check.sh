#!/usr/bin/env bash
# R06 only. Everything runs against the local Git objects and memory sinks.
set -euo pipefail
cd "$(dirname "$0")/.."
read -r seq dsp < <(python3 -B -c '
import json
with open("r06/bindings.json") as f:
    spec = json.load(f)
print(spec["score"]["commit"], spec["controls"]["commit"])
')
b=build-r06
mkdir -p "$b"/{score,dsp/build-r05,results}
git -C ../.. archive "$seq":labs/sequencer include src studio/project.hpp r04/{project.hpp,README.md,fixtures} |
  tar -x -C "$b/score"
git -C ../.. archive "$dsp":labs/dsp-vm r05/{prepare.py,bindings.json,control.hpp,results/trace.csv} examples/{ensemble.rack,echo.dsp} |
  tar -x -C "$b/dsp"
# R05's own generator verifies all four R04 digests and embeds the actual SQC bytes.
python3 -B "$b/dsp/r05/prepare.py" "$b/score"
flags=(-std=c++20 -DPATCHBAY_FIXED16=1 -Iinclude -I"$b"/score -I"$b"/score/include
       -I"$b"/dsp/r05 -I"$b"/dsp/build-r05)
src=(r06/replay.cpp src/engine.cpp "$b"/score/src/{editor,player,record,transport}.cpp)
c++ "${flags[@]}" -Wall -Wextra -O2 "${src[@]}" -o "$b/replay"
"$b/replay" > "$b/native.csv"
python3 -B r06/verify.py "$b"
# Existing portable routing regressions use only in-memory numerical fixtures.
c++ -std=c++17 -O2 -Iinclude tests/score.cpp src/engine.cpp -o "$b/routing-regression"
"$b/routing-regression"
if [[ ${FULL:-0} == 1 ]]; then
  c++ "${flags[@]}" -O1 -g -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all \
    "${src[@]}" -o "$b/sanitized"
  "$b/sanitized" | cmp "$b/native.csv" -
  echo "ASan and UBSan passed"
  if ! command -v em++ >/dev/null; then source /opt/emsdk/emsdk_env.sh >/dev/null; fi
  em++ "${flags[@]}" -O2 "${src[@]}" -sENVIRONMENT=node -sFILESYSTEM=0 -sSTACK_SIZE=1048576 -o "$b/replay.js"
  node "$b/replay.js" | cmp "$b/native.csv" -
  echo "Node WASM matched native"
  for cpu in cortex-m33 cortex-m0plus; do
    target=(-mcpu="$cpu" -mthumb -Os -ffreestanding -fno-exceptions -fno-rtti)
    arm-none-eabi-g++ "${flags[@]}" "${target[@]}" -c src/engine.cpp -o "$b/$cpu-engine.o"
    arm-none-eabi-g++ "${flags[@]}" "${target[@]}" -c r06/footprint.cpp -o "$b/$cpu-binding.o"
    arm-none-eabi-size "$b/$cpu-"*.o
  done
fi
diff -ru r06/results "$b/results"
echo "Local R06 traces matched"
