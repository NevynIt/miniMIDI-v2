#!/bin/bash
set -euo pipefail
umask 077
cd "$(dirname "$0")"
here=$PWD
out=$(realpath "$1")
d=$out/r91
[[ -d $d ]] || bash prepare.sh "$out"
stop=/tmp/minimidi-watch-20261219/STOP
running(){ [[ ! -e $stop && ! -L $stop ]] || exit 97; }
running
export PATH="$PATH:/opt/emsdk/upstream/emscripten"
cd "$d/labs/dsp-vm"
source r64/flags.sh
flags+=(-I"$d" -I"$out/r65" -I"$here/../r65" -I../sequencer -I../sequencer/include -I.
       -DR65_EXTENDED -fno-exceptions -fno-rtti -fno-threadsafe-statics -ffunction-sections -fdata-sections)
units=("$here"/{restore,render}.cpp "$b"/{native,vm}.cpp ../sequencer/src/{transport,player,record,editor}.cpp "$here"/../r65/store.cpp)
host=("$here"/{media,console}.cpp -DR91_HOST)
if [[ ${2:-all} =~ ^(native|all)$ ]];then
    echo "{ global: action; state; trace; media; local: *; };" >"$d/api.map"
    for version in engine paged;do
        variant=()
        if [[ $version == paged ]];then variant+=(-DR91_PAGED);fi
        g++ "${variant[@]}" "${flags[@]}" -O2 -shared -fPIC -DR91_SEED "${units[@]}" "${host[@]}" \
          "$out"/r65/{ff,ffunicode}.o -Wl,--gc-sections,--version-script="$d/api.map" -Wl,--no-undefined -o "$d/$version.so"
        running
    done
fi
running
if [[ ${2:-all} =~ ^(wasm|all)$ ]];then
    em++ "${flags[@]}" -O3 "${units[@]}" "${host[@]}" "$out"/r65/{ff,ffunicode}.wasm.o \
        --no-entry -sSTANDALONE_WASM -sFILESYSTEM=0 -sSTACK_SIZE=131072 -sINITIAL_MEMORY=16777216 \
        -sEXPORTED_FUNCTIONS=_action,_state,_trace,_image -o "$d/restore.wasm"
fi
if [[ ${2:-all} =~ ^(arm|all)$ ]];then
    for profile in cortex-m33 cortex-m33-psram cortex-m0plus cortex-m0plus-paged;do
        running
        cpu=${profile%-psram}
        cpu=${cpu%-paged}
        dir="$d/$profile"
        mkdir -p "$dir"
        abi=(-Os -Wno-psabi -mthumb -mcpu="$cpu" -fstack-usage -ffunction-sections -fdata-sections)
        if [[ $profile == *-psram ]];then abi+=(-DR91_PSRAM);fi
        if [[ $profile == *-paged ]];then abi+=(-DR91_PAGED);fi
        if [[ $cpu == cortex-m33 ]];then abi+=(-march=armv8-m.main+fp+dsp -mfloat-abi=softfp);fi
        for src in "${units[@]}" "$here/console.cpp";do
            running
            arm-none-eabi-g++ "${flags[@]}" "${abi[@]}" -c "$src" -o "$dir/$(basename "$src").o"
        done
        for src in ff ffunicode;do
            arm-none-eabi-gcc "${abi[@]}" -c "$out/r65/$src.c" -o "$dir/$src.c.o"
        done
        arm-none-eabi-ld -r --gc-sections -u action -u mounted -Map="$dir.map" "$dir"/*.o -o "$dir.o"
        arm-none-eabi-objdump -rC "$dir.o" > "$dir.reloc"
        if grep -E 'R_ARM_[A-Z0-9_]+[[:space:]]+(dsp::validate|dsp::Program::entry|operator new|malloc)' "$dir.reloc";then exit 1;fi
        arm-none-eabi-size -A "$dir.o" | awk -v cpu="$profile" '/^\.(text|rodata|time_critical)/{rom+=$2} /^\.(bss|data)/{ram+=$2} /^\.psram/{ps+=$2} END{print cpu,rom,ram,ps+0}'
    done | tee "$d/arm.txt"
fi
