set -euo pipefail
cd "$(dirname "$0")"
export BASE=${BASE:-/mnt/data/Firmware}
(cd "$BASE"; sha256sum --quiet -c -; sha256sum --quiet -c R214/pins) < pins
for n in 204 206 207 213 234 236; do (cd "$BASE/R$n";sha256sum --quiet -c SHA256SUMS); done
mkdir -p build
export PYTHONPATH="$BASE/R236:/workspace/labs/dsp-vm/labs/dsp-vm/build-r132/tools:${PYTHONPATH:-}"
python3 -B pack.py > build/plans.inc
flags=(-Ibuild -I"$BASE/R204/include" -I"$BASE"/R{206,207,214,236} -Os -Wall -Wextra -Werror -std=c11 -ffunction-sections -fdata-sections)
src=(manager.c demo.c "$BASE"/{R207/memory,R214/scheduler,R236/loader}.c)
gcc "${flags[@]}" -DNATIVE -DHOST236 "${src[@]}" -o build/host
build/host <actions.txt >build/native.csv
arm-none-eabi-gcc "${flags[@]}" -mcpu=cortex-m33 -mthumb -ffreestanding -nostartfiles -Wl,-Ttext=0x20030000,--gc-sections,-e,step,-u,field "${src[@]}" -o build/demo.elf
arm-none-eabi-size build/demo.elf
arm-none-eabi-objcopy -O binary build/demo.elf build/demo.bin
diff -u golden.csv build/native.csv
PYTHONPATH="/workspace/labs/dsp-vm/labs/dsp-vm/build-r132/tools:$PYTHONPATH" python3 -B replay.py
diff -u trace.json build/trace.json
sha256sum build/demo.bin build/trace.json
