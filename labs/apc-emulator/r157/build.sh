#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
dest=build/r157
mkdir -p "$dest"
core=pocket/engine/labs
engine=(-I"$core/patchbay/include" -I"$core/sequencer/include" -DPATCHBAY_FIXED16 "$core"/patchbay/src/engine.cpp "$core"/sequencer/src/{editor,player,transport,record}.cpp)
flags=(-std=c++17 -fno-rtti -fno-exceptions -Wall -Wextra -Werror)
em=${EMXX:-/opt/emsdk/upstream/emscripten/em++}
case "${1:-native}" in
  native)
    native=("${CXX:-g++}" "${flags[@]}" -g -O1 -fsanitize=address,undefined -no-pie)
    "${native[@]}" r157/test.cpp -o "$dest/controls"
    "$dest/controls"
    "${native[@]}" r157/replay.cpp "${engine[@]}" -o "$dest/replay"
    "$dest/replay"
    ;;
  wasm)
    "$em" "${flags[@]}" -O2 r157/test.cpp -sSINGLE_FILE -o "$dest/controls.cjs"
    node "$dest/controls.cjs"
    "$em" "${flags[@]}" -O2 r157/replay.cpp "${engine[@]}" -sSINGLE_FILE -sSTACK_SIZE=131072 -o "$dest/replay.cjs"
    node "$dest/replay.cjs"
    ;;
  compare)
    for version in current reference; do
      extra=()
      if [[ $version == reference ]]; then
        extra=(-DREFERENCE -std=c++20 -I"$core/apc-emulator" -I"$core/apc-emulator/build/r101")
      fi
      "${CXX:-g++}" "${flags[@]}" "${extra[@]}" r157/compare.cpp "${engine[@]}" -o "$dest/$version"
      "$dest/$version" > "$dest/$version.bin"
    done
    cmp "$dest/reference.bin" "$dest/current.bin"
    echo "$(( $(wc -c < "$dest/current.bin") / 293 )) identical 55-lamp and key frames"
    sha256sum "$dest/current.bin"
    ;;
  graph)
    pin=e3cd03835a3d5daca817a57dbe626b63e553c542
    if [[ -d inputs/r158 ]]; then R158=inputs/r158; R159=inputs/r159; fi
    graph=${R158:-$dest/graph}
    if [[ -z ${R158:-} ]]; then
      mkdir -p "$graph"
      for file in graph.hpp maps.hpp adapters.hpp project.hpp; do
        git show "$pin:labs/patchbay/r158/$file" > "$graph/$file"
      done
    fi
    rack=${R159:-/mnt/data/miniMIDI-parity/R159/runtime}
    "${CXX:-g++}" "${flags[@]}" -std=c++20 -O1 -c "$rack/engine.cpp" -o "$dest/engine.o"
    "${CXX:-g++}" "${flags[@]}" -I"$graph" -I"$rack" -O1 -fsanitize=address,undefined -no-pie r157/graph-test.cpp "$dest/engine.o" -o "$dest/graph-test"
    "$dest/graph-test"
    ;;
  arm)
    for cpu in cortex-m0plus cortex-m33; do
      obj="$dest/$cpu.o"
      arm-none-eabi-g++ "${flags[@]}" -Os -mcpu="$cpu" -mthumb -c r157/size.cpp -o "$obj"
      arm-none-eabi-size "$obj"
      arm-none-eabi-nm -S --radix=d "$obj" | grep -E ' B (surface|display|leds)$| D project$'
    done
    ;;
  web)
    mkdir -p web/shared
    "$em" "${flags[@]}" -O2 r157/bridge.cpp "${engine[@]}" --no-entry -sMODULARIZE=1 -sEXPORT_NAME=SharedBand -sSINGLE_FILE=1 -sFILESYSTEM=0 -sENVIRONMENT=web -sSTACK_SIZE=131072 -sEXPORTED_RUNTIME_METHODS=UTF8ToString,HEAP16,HEAPU8 -o web/shared/band.js
    ;;
  *) exit 2 ;;
esac
