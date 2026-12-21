#!/usr/bin/env bash
# Build the original player twice. No device SDK or live checkout is used.
set -euo pipefail
cd "$(dirname "$0")/.."
repo=${REPLAY_GIT:-$(git rev-parse --show-toplevel)}
out=$PWD/build/r108
src=$out/input
mkdir -p "$src"
extract() { git -C "$repo" archive "$@" | tar -xf - -C "$src"; }
extract 3e51dc1857a76ee8c4a7ca0192a71ab9c0dfe433 \
  labs/apc-emulator/{performance,r101,r66/files.hpp,r68/drums.hpp} \
  labs/patchbay/{include,src} labs/sequencer/{include,src} \
  labs/lua-runtime/vendor/lua-5.4.8.tar.gz
extract 7fedc261542f8c77892100a190e8be594f8a26d3 labs/sequencer/r106/{rehearsal.hpp,fixtures}
extract afd6c86643137193e262bf1ee7957ff1668a95de labs/mmedia/r98/stage/BANK.BIN
extract 2108a8d2c362fe6fe02c0d2c96c4b88bdf3174ba labs/stack-boot/r104/halo.hpp
extract 2fa0285b18d96fb6adcecb045dfd9ec2a7769eb1 labs/patchbay/r100/{r101.patch,sessions.hpp}
cmp r108/board/rehearsal.hpp "$src/labs/sequencer/r106/rehearsal.hpp"
driver=$PWD/r108
cd "$src/labs/apc-emulator"
bash r101/build.sh prepare
python3 - <<'PY'
from pathlib import Path
from zlib import crc32
b = Path('../mmedia/r98/stage/BANK.BIN').read_bytes()
assert len(b) == 64648 and crc32(b) == 0xbf5ab681
Path('build/r101/card.inc').write_text(','.join(map(str,b)))
PY
if [[ ${1:-} == prepare ]]; then exit; fi
common=(-std=c++20 -O3 -I. -Iperformance -Ibuild/r101 -I../patchbay/include -I../sequencer/include
  -I../sequencer/r106 -I../stack-boot/r104 -DAPC_LIVE_SAMPLES=1 -DPATCHBAY_FIXED16=1
  -fno-exceptions -fno-rtti "$driver/replay.cpp" ../patchbay/src/engine.cpp
  ../sequencer/src/{editor,player,transport,record}.cpp)
# Keep the optional integration separate, including its generated headers.
mkdir -p integration/r101
cp r101/player.hpp integration/r101/
for include in r96 r97 r99; do ln -sfn "../../r101/$include" "integration/r101/$include"; done
cp ../patchbay/r100/sessions.hpp integration/r101/
(cd integration && ln -sfn ../performance performance && patch -s -p1 < ../../patchbay/r100/r101.patch)
compile() {
  local name=$1
  shift
  g++ "$@" "${common[@]}" -o "$out/$name"
  "${EMXX:-/opt/emsdk/upstream/emscripten/em++}" "$@" "${common[@]}" \
    --no-entry -sMODULARIZE=1 -sEXPORT_NAME=Replay -sSINGLE_FILE=1 -sFILESYSTEM=0 \
    -sENVIRONMENT=web,node -sSTACK_SIZE=393216 -sEXPORTED_RUNTIME_METHODS=HEAPU8 \
    -o "$out/$name.js"
}
compile stock &
pid=$!
compile sessions -Iintegration
wait "$pid"
