#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
d=/mnt/data/Firmware
(cd "$d";sha256sum -c "$OLDPWD/pins";for i in R204 R206 R207 R237 R271 R281; do (cd "$i";sha256sum --quiet -c SHA256SUMS);done)
export PYTHONPATH=/workspace/labs/dsp-vm/labs/dsp-vm/build-r132/tools
python3 -B reference.py try1.json main{1..4}.json fault.json
for variant in first main1 fault 512 1024 1824;do
 echo "$variant"
 export SOURCE=run.c EXTRA=
 case "$variant" in
 first) SOURCE=first.c;;
 main1) EXTRA=-DINITIAL;;
 fault) EXTRA='-DINITIAL -DFAULT';;
 *) EXTRA=-DSLICE=$variant;;
 esac
 bash build.sh
 for m in a c; do
  test -z "$(arm-none-eabi-nm -u build/$m.elf)"
  arm-none-eabi-objdump -h build/$m.elf | awk '/^  [0-9]+ / && $2 ~ /\.(text|rodata|data|bss)$/ {print $2,$3,$4; if ($4 !~ /^200/) exit 1}'
 done
 sha256sum build/{a,c}.bin
done
gcc -std=c11 -O2 -Wall -Werror -I$d/R237 -I$d/R204/include -I$d/R206 -I$d/R207 windows.c $d/R{206/clock,207/memory,237/link}.c -o build/windows
python3 -c 'import json
for n in range(1,5):print(*json.load(open("main%d.json"%n))["A"]["pcm"])' | build/windows
