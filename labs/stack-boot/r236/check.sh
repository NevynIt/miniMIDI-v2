set -eu
cd "$(dirname "$0")"
export BASE=${BASE:-/mnt/data/Firmware}
for i in 204 207 213 234;do (cd "$BASE/R$i"; sha256sum --quiet -c SHA256SUMS);done
grep -q 1ce55d19b1374744b0a157f0f4a245b5cda60c47 "$BASE/R204/REVISION"
grep -q 5da3a0b6a82b13512d4db3f404324a6fb714a1c7 "$BASE/R213/REVISION"
grep -q 86442b88bbe4343264970956275af80274d29577 "$BASE/R207/REVISION"
grep -q 0f82d7eb67d49d072576e352d1dfa8eb40f2cae1 "$BASE/R234/REVISION"
mkdir -p build
flags=(-I"$BASE/R204/include" -I"$BASE/R207" -std=c11 -Os -Wall -Wextra -Werror -ffunction-sections -fdata-sections)
gcc "${flags[@]}" -DHOST236 loader.c "$BASE/R207/memory.c" host.c -o build/host
for cpu in cortex-m0plus cortex-m33;do
 arm-none-eabi-gcc "${flags[@]}" -mcpu="$cpu" -ffreestanding -mthumb -nostdlib -Wl,-Ttext=0x20030000,--gc-sections,-e,prepare236,-u,advance236,-u,route236,-u,run236,-u,mm_init loader.c "$BASE/R207/memory.c" -lgcc -o build/$cpu.elf
 arm-none-eabi-size build/$cpu.elf
 arm-none-eabi-objcopy -O binary build/$cpu.elf build/$cpu.bin
done
PYTHONPATH="${PYTHONPATH:-}:/workspace/labs/dsp-vm/labs/dsp-vm/build-r132/tools" python3 -B replay.py
diff -u golden.json build/trace.json
sha256sum build/*.bin build/trace.json
