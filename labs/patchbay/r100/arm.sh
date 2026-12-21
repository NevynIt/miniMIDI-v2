#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
test ! -e /tmp/minimidi-watch-20261219/STOP
out=../build-r100
echo "cpu,revision,playerBytes,hostBytes,ownerBytes,objectText,largestFunctionFrame" > "$out/arm.csv"
for cpu in cortex-m33 cortex-m0plus; do
  for revision in R101 R100; do
    flags=()
    if [ "$revision" = R101 ]; then flags+=(-DORIGINAL_PLAYER); fi
    name="$out/$cpu-$revision"
    arm-none-eabi-g++ -mcpu="$cpu" -mthumb -mfloat-abi=soft -Os -fstack-usage -ffreestanding \
      "$@" "${flags[@]}" -c arm.cpp -o "$name.o"
    bytes() { arm-none-eabi-nm -S --radix=d "$name.o" | awk -v sym=sizeof_"$1" '$4==sym{print $2+0}'; }
    text=$(arm-none-eabi-size "$name.o" | awk 'NR==2 {print $1}')
    peak=$(awk -F '\t' '$2>m{m=$2}END{print m}' "$name.su")
    echo "$cpu,$revision,$(bytes player),$(bytes host),$(bytes owners),$text,$peak" >> "$out/arm.csv"
  done
done
cat "$out/arm.csv"
