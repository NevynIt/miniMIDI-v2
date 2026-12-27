#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
d=${FIRMWARE:-/mnt/data/Firmware}
(cd "$d";sha256sum --quiet -c "$OLDPWD/imports";for i in R{204,206,207,209,219,271,279};do (cd "$i";sha256sum --quiet -c SHA256SUMS);done)
sha256sum --quiet -c inputs
b=$(mktemp -d)
trap 'rm -rf "$b"' EXIT
mkdir -p "$b/r102/results" "$b/r112/results"
cp pins/analyze.py "$b/r102/"
cp pins/timings.json "$b/r102/results/"
cp pins/measure.py "$b/r112/"
cp pins/{counters.json.gz,runs.csv} "$b/r112/results/"
python3 "$b/r102/analyze.py"
python3 "$b/r112/measure.py" > "$b/measured"
head -1 "$b/measured"
python3 prepare.py "$b" "$d"
cmp trace.html "$b/trace.html"
flags=(-std=c11 -Wall -Wextra -Werror -I"$b" -I"$d/R204/include" -I"$d/R206" -I"$d/R207" -I"$d/R209/include" -I"$d/R219")
src=(host277.c "$d/R209/comm.c" "$d/R219/audio.c" "$d/R206/clock.c" "$d/R207/memory.c")
gcc "${flags[@]}" -O2 -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all "${src[@]}" replay.c -o "$b/test"
"$b/test" > "$b/output"
diff -u golden.txt "$b/output"
cat "$b/output"
echo '#include "host277.h"' > "$b/state.c"
echo "host277 instance;" >> "$b/state.c"
arm-none-eabi-gcc "${flags[@]}" -I. -mcpu=cortex-m33 -mthumb -mfloat-abi=soft -c "$b/state.c" -o "$b/state.obj"
(cd "$b"; arm-none-eabi-size state.obj)
arm-none-eabi-gcc -dumpfullversion
for f in "${src[@]}";do
 arm-none-eabi-gcc "${flags[@]}" -Os -mcpu=cortex-m33 -mthumb -mfloat-abi=soft -ffreestanding -fstack-usage -c "$f" -o "$b/$(basename "$f" .c).o"
done
(cd "$b"; arm-none-eabi-size *.o;sha256sum host277.o;cat host277.su;arm-none-eabi-ld -r *.o -o combined.o;arm-none-eabi-nm -u combined.o)
