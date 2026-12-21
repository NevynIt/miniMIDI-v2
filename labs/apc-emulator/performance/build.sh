#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/live web/live
stock=(../patchbay/src/engine.cpp ../sequencer/src/{editor,player,transport,record}.cpp)
flags=(-std=c++20 -Ibuild/live -I../patchbay/include -I../sequencer/include -DPATCHBAY_FIXED16 -Wall -Wextra -Werror -fno-exceptions -fno-rtti)
if [[ ${1:-all} != all ]]; then
  record=$(bash performance/roles.sh)
  [[ $record =~ ^ROLES\ [0-7]{64}$ ]]
  printf 'inline constexpr char kitDefinition[] = "%s";\n' "$record" >build/live/kit_roles.inc
fi
case ${1:-all} in
  native) g++ "${flags[@]}" -g -O1 -no-pie -fsanitize=address,undefined performance/test.cpp "${stock[@]}" -o build/live/test; build/live/test | tee build/live/native.log ;;
  web) /opt/emsdk/upstream/emscripten/em++ "${flags[@]}" -O3 performance/bridge.cpp "${stock[@]}" --no-entry -sMODULARIZE=1 -sEXPORT_NAME=LivePanel -sSINGLE_FILE=1 -sFILESYSTEM=0 -sENVIRONMENT=web,node -sSTACK_SIZE=393216 -sEXPORTED_RUNTIME_METHODS=UTF8ToString,HEAP16,HEAPU8 -o web/live/core.js
  python3 performance/pack.py ;;
  pico) bash performance/pico.sh ;;
  all) bash performance/build.sh native; bash performance/build.sh web; bash performance/build.sh pico ;;
  *) exit 2 ;;
esac
