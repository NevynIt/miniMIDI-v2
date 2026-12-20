#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
test ! -e /tmp/minimidi-watch-20261219/STOP && test ! -L /tmp/minimidi-watch-20261219/STOP || exit 99
b=build-r35
mkdir -p "$b/dsp" "$b/results"
python3 tools/fm_table.py "$b/fm.inc"
python3 tools/table.py "$b/sine.inc" 1 16
python3 r35/prepare.py
flags=(-std=gnu++20 -I"$b" -Ir35 -I../audio-buffers/src -Iinclude -Iinclude/dsp
       -DDSP_CORE_ONLY=1 -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32
       -DDSP_FM_WEIGHT_BITS=15 -DDSP_FM_ROUND=1 -DDSP_NATIVE_CHAIN=1)
if [[ ${1:-} != --fast ]]; then
    c++ "${flags[@]}" -O2 r35/reference.cpp src/native.cpp -o "$b/reference"
    "$b/reference" > "$b/phrases.bin"
    "$b/reference" desk > "$b/desk.bin"
    c++ "${flags[@]}" -Ispread -O2 r33/reference.cpp src/native.cpp -o "$b/solo"
    "$b/solo" 10 > "$b/solo.pcm"
    c++ "${flags[@]}" -O1 r35/assemble.cpp src/program.cpp src/native.cpp -o "$b/assemble"
    "$b/assemble" > "$b/scores.inc"
fi
arm=(-mcpu=cortex-m33 -march=armv8-m.main+fp+dsp -mthumb -mfloat-abi=softfp -mcmse)
compile() {
    test ! -e /tmp/minimidi-watch-20261219/STOP && test ! -L /tmp/minimidi-watch-20261219/STOP || exit 99
    arm-none-eabi-g++ "${flags[@]}" "${arm[@]}" -O3 -mlong-calls -ffunction-sections -fdata-sections \
        -ffreestanding -fno-unwind-tables -fno-rtti -fno-exceptions -fstack-usage -c "$@"
}
for n in 2 1 5 32; do
    compile -DOP=fm$n -DALGO=$n -DENTRY_NAME=block$n r35/fm.cpp -o "$b/fm$n.o"
done
for name in table envelope interpreter scores host; do
    compile "r35/$name.cpp" -o "$b/$name.o"
done
cd "$b"
arm-none-eabi-g++ "${arm[@]}" -nostartfiles --specs=nosys.specs -Wl,--gc-sections,--emit-relocs,-T,../r35/guest.ld,-Map=study.map \
    table.o envelope.o fm2.o fm1.o fm5.o fm32.o scores.o interpreter.o host.o -o study.elf
arm-none-eabi-size -A study.elf | sed -n '1,16p'
arm-none-eabi-objdump -r study.elf >links.txt
cd ..
python3 -B r35/pack.py
