#!/usr/bin/env bash
# No device access or SDK. Extract the released sources by object ID.
set -euo pipefail
cd "$(dirname "$0")/.."
dest=$PWD/build/r145
src=$dest/in
driver=$PWD/r145
mkdir -p "$src"
repo=${R145_GIT:-$(git rev-parse --show-toplevel)}
extract() { git -C "$repo" archive "$@" | tar -xf - -C "$src"; }
extract 0bf26225b8b2d7390c19b33ed13f2fbf729883d7 \
 labs/apc-emulator/{performance,r101,r105,r110,r136,r66/files.hpp,r68/drums.hpp} \
 labs/patchbay/{include,src} labs/sequencer/{include,src} labs/lua-runtime/vendor/lua-5.4.8.tar.gz
extract e8289ff0df8027ced14333c0d265ff7b21820a60 labs/usb-descriptors/r96/host.hpp
extract 2ad3f48fd371ed0554dfa8faa9f8abe2e0afa41f labs/probe-hub/r111/results.json
cd "$src/labs/apc-emulator"
bash r101/build.sh prepare
# Keep the real R110 init, drain and render verbatim. Substitute the platform,
# omit the service console, hardware headers and disk preload.
python3 - <<'PY'
from pathlib import Path
src = Path('r110/show.hpp').read_text()
def region(a,b):
    return src[src.index(a):src.index(b)]
inc = region('namespace travel {','#include "check.hpp"') + region('namespace travel {\nvoid init()', 'void media()') + region('void bind(bool usb)', 'bool control(')
Path('build/r101/travel.inc').write_text(inc+'}\n')
PY
args=(-std=c++20 -O3 -I. -Iperformance -Ibuild/r101 -I../usb-descriptors -I../patchbay/include -I../sequencer/include
 -DAPC_R105=1 -DAPC_R110=1 -DAPC_LIVE_SAMPLES=1 -DPATCHBAY_FIXED16=1 -fno-exceptions -fno-rtti
 "$driver/fixture.cpp" ../patchbay/src/engine.cpp ../sequencer/src/{editor,player,transport,record}.cpp)
"${EMXX:-/opt/emsdk/upstream/emscripten/em++}" "${args[@]}" \
 --no-entry -sMODULARIZE=1 -sEXPORT_NAME=Travel -sSINGLE_FILE=1 -sFILESYSTEM=0 \
 -sENVIRONMENT=web,node -sSTACK_SIZE=393216 -sEXPORTED_RUNTIME_METHODS=HEAP16,UTF8ToString \
 -o "$dest/travel.js"
