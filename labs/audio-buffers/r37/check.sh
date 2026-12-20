#!/bin/bash
# Offline only. No driver, device access or playback.
set -euo pipefail
cd "$(dirname "$0")/.."
export PYTHONDONTWRITEBYTECODE=1
stop=/tmp/minimidi-watch-20261219/STOP
checkpoint(){ if test -e "$stop" || test -L "$stop";then exit 125;fi; }
checkpoint
dir=build/r37
mkdir -p "$dir"
cmake -G Ninja -B "$dir/upstream" -S r37 -DTRAFFIC=ON -DCMAKE_BUILD_TYPE=Release > "$dir/up.log"
cmake --build "$dir/upstream" -j4 >> "$dir/up.log"
g++ -O3 -std=c++20 src/render.cpp -o "$dir/switchback"
checkpoint
python3 r37/fixtures.py
flags=(-std=c++20 -Wall -Wextra -Werror -pedantic -I src -I "$dir")
g++ "${flags[@]}" -O3 r37/model.cpp -o "$dir/model"
(cd "$dir" && ./model)
checkpoint
if [[ "${1:-}" == --extended ]]; then
    g++ "${flags[@]}" -O1 -g -fsanitize=address,undefined -no-pie -fno-sanitize-recover=all r37/model.cpp -o "$dir/san"
    (cd "$dir" && ./san)
    checkpoint
    em++ -std=c++20 -I src -I "$dir" -O3 -UNDEBUG -fno-exceptions r37/model.cpp -o "$dir/node.js" \
      -sSTACK_SIZE=524288 -sMODULARIZE=1 -sEXPORTED_FUNCTIONS=_rehearse -sEXPORTED_RUNTIME_METHODS=HEAPU8 -sSINGLE_FILE=1 -sENVIRONMENT=node
    node r37/wasm.cjs
    bash r37/arm.sh
fi
checkpoint
cmp "$dir/changes.inc" r37/results/changes.inc
python3 r37/replay.py
python3 - <<'PY'
from pathlib import Path
import sys
sys.path.insert(0,"r37")
import replay
assert replay.swap(replay.reference())==Path("build/r37/ref.bin").read_bytes()
print("The full 16-channel file matches the native model.")
PY
checkpoint
python3 r37/boundaries.py
