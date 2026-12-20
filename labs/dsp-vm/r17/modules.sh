#!/usr/bin/env bash
# No USB or media access. Build freestanding guest code for a disposable model card.
set -euo pipefail
cd "$(dirname "$0")/.."
b=build-r17
mkdir -p "$b"/{results,modules}
python3 tools/fm_table.py "$b/fm.inc"
python3 tools/table.py "$b/sine.inc" 1 16
python3 r17/prepare.py
source r17/flags.sh
m33=(-mcpu=cortex-m33 -march=armv8-m.main+fp+dsp -mcmse)
for n in glass wire mist wrong hard stall; do
    test ! -e /tmp/minimidi-watch-20261219/STOP
    test ! -L /tmp/minimidi-watch-20261219/STOP
    args=("${m33[@]}" -mfloat-abi=softfp)
    case "$n" in
      wire) args+=(-DHELPER);;
      mist) args+=(-DHELPER -fpie);;
      wrong) args=(-mcpu=cortex-m0plus -mfloat-abi=soft);;
      hard) args=("${m33[@]}" -mfloat-abi=hard);;
      stall) args+=(-DSTALL_TEST);;
    esac
    f="$b/modules/$n"
    arm-none-eabi-g++ -mthumb "${args[@]}" "${flags[@]}" -O3 -ffreestanding -fno-rtti \
      -fno-exceptions -fno-unwind-tables -fno-asynchronous-unwind-tables \
      -ffunction-sections -fdata-sections -nostdlib -Wl,-T,r17/voice.ld,--gc-sections,--emit-relocs,--no-undefined \
      r17/voice.cpp -o "$f.elf"
    arm-none-eabi-objcopy -j .voice -O binary "$f.elf" "$f.bin"
    arm-none-eabi-objdump -dr "$f.elf" > "$f.dis"
    arm-none-eabi-readelf -AhSWr "$f.elf" > "$f.audit"
done
python3 r17/pack.py
