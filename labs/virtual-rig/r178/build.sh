#!/bin/bash
set -eu
here=$(cd "$(dirname "$0")";pwd)
cd "${1:-$here/android}"
bash inputs.sh
mkdir -p assets out
python3 bank.py
python3 mobile-runtime.py
python3 "$here/extract.py"
cp "$here"/{api.inc,banks.hpp,control.hpp} out/runtime
r=out/runtime
args=(-std=c++20 -Os -fno-exceptions -fno-rtti -I$r -I$r/vendor/r160 -Ideps/reference $r/*.cpp $r/vendor/r159/engine.cpp $r/vendor/r160/src/*.cpp)
case ${2:-all} in
native|all) g++ "${args[@]}" out/replay.cpp out/control.cpp -shared -fPIC -o out/player.so ;;
esac
case ${2:-all} in
web|all) ${EMXX:-/opt/emsdk/upstream/emscripten/em++} "${args[@]}" out/replay.cpp out/control.cpp --no-entry -sFILESYSTEM=0 -sSTACK_SIZE=524288 -sINITIAL_MEMORY=67108864 -sALLOW_MEMORY_GROWTH -sMODULARIZE -sEXPORT_NAME=Crossing -sEXPORTED_FUNCTIONS=_buffer,_install,_loadProject,_storeProject,_projectData,_cmd,_mute,_render,_drain,_view,_message,_start,_input,_output,_sizeOut,_trace,_rows,_audio,_footprint -o out/player.js ;;
esac
case ${2:-all} in
small|all) g++ "${args[@]}" -DCROSSING_SMALL "$here/small.cpp" -o out/small
 g++ "${args[@]}" -DCROSSING_SMALL out/control.cpp "$here/pack.cpp" -o out/packtest ;;
esac
if [[ ${2:-all} = arm ]]; then
 arm-none-eabi-g++ -Wno-psabi -mcpu=cortex-m33 -mthumb -mfloat-abi=soft "${args[@]}" -DCROSSING_SMALL -ffunction-sections -fdata-sections -r out/control.cpp -o out/player-m33.o
 arm-none-eabi-size out/player-m33.o
fi
