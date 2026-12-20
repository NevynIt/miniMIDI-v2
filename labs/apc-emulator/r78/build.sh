#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD/r78
out=$PWD/build/r78
cd "$out/labs/dsp-vm"
source r64/flags.sh
card=build-r76
store=../object-store/r65
seq=../sequencer
export PATH="$PATH:/opt/emsdk/upstream/emscripten"
stop=/tmp/minimidi-watch-20261219/STOP
running(){ [[ ! -e $stop && ! -L $stop ]] || exit 97; }
running
flags+=(-I$card -I$store -I$seq -I$seq/include -I. -fno-exceptions -fno-rtti -fno-threadsafe-statics)
units=("$root/engine.cpp" "$b"/{native,vm}.cpp "$seq"/src/{transport,player,record,editor}.cpp "$store/store.cpp")
case "$1" in
  arm)
    for profile in cortex-m33 cortex-m0plus cortex-m33-internal; do
      cpu=${profile%-internal}
      running
      dir="$out/$profile"
      mkdir -p "$dir"
      abi=(-Os -mthumb -mcpu="$cpu" -fstack-usage -ffunction-sections -fdata-sections)
      if [[ $profile == $cpu ]]; then abi+=(-DR78_PSRAM); fi
      if [[ $cpu == cortex-m33 ]]; then abi+=(-march=armv8-m.main+fp+dsp -mfloat-abi=softfp); fi
      for src in "${units[@]}"; do
        arm-none-eabi-g++ "${flags[@]}" "${abi[@]}" -c "$src" -o "$dir/$(basename "$src").o"
      done
      for src in ff ffunicode; do
        arm-none-eabi-gcc "${abi[@]}" -c "$card/$src.c" -o "$dir/$src.c.o"
      done
      arm-none-eabi-ld -r --gc-sections -u startSet -u inputSet -u cancelSet -u readSet -u oledSet -u ledSet -u labelSet -u audioSet -u mountedSet -Map="$dir.map" "$dir"/*.o -o "$dir.o"
      arm-none-eabi-objdump -rC "$dir.o" > "$dir.reloc"
      if grep -E 'R_ARM_[A-Z0-9_]+[[:space:]]+(dsp::validate|dsp::Program::entry|operator new|malloc)' "$dir.reloc"; then exit 1; fi
      arm-none-eabi-size -A "$dir.o" | awk -v cpu="$profile" '/^\.(text|rodata|time_critical)/ {rom+=$2} /^\.(bss|data)/ {ram+=$2} /^\.psram/ {ps+=$2} END {print cpu,rom,"text + rodata,",ram,"data + bss,",ps+0,"sample bank"}'
    done ;;
  wasm)
    for f in ff ffunicode; do
      emcc -Oz -c "$card/$f.c" -o "$card/$f.wasm.o"
    done
    em++ "${flags[@]}" -O3 -DR78_HOST "${units[@]}" "$store/sandbox.cpp" "$card"/{ff,ffunicode}.wasm.o \
      --no-entry -sMODULARIZE=1 -sEXPORT_NAME=createNightSet -sSINGLE_FILE=1 -sFILESYSTEM=0 \
      -sENVIRONMENT=web,node -sSTACK_SIZE=131072 -sINITIAL_MEMORY=16777216 \
      -sEXPORTED_RUNTIME_METHODS=UTF8ToString,HEAP16,HEAPU8,HEAP32 -o "$out/engine.js" ;;
  native)
    g++ "${flags[@]}" -DR78_HOST -O1 -g -ffunction-sections -fdata-sections -Wl,--gc-sections -fno-omit-frame-pointer -fsanitize=address,undefined -no-pie \
      "${units[@]}" "$store/sandbox.cpp" "$card"/{ff,ffunicode}.o "$root/native.cpp" -o "$out/native" ;;
  *) exit 2 ;;
esac
