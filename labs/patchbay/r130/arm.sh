#!/usr/bin/env bash
# No link, HAL or board I/O. Use R119's existing render and controller.
set -euo pipefail
out=../build-r130
echo 'role,cpu,text,data,bss,largestFrame' > "$out/arm.csv"
for cpu in cortex-m33 cortex-m0plus; do
    for role in A C; do
        test ! -e /tmp/minimidi-watch-20261219/STOP
        name=$out/$cpu-$role
        arm-none-eabi-g++ -mcpu="$cpu" -mthumb -mfloat-abi=soft -Os -fstack-usage -ffreestanding \
            -std=c++17 -DWORKER_"$role" "$@" -c target.cpp -o "$name.o"
        sizes=$(arm-none-eabi-size "$name.o" | awk 'NR==2 {print $1 "," $2 "," $3}')
        peak=$(awk -F '\t' '$2>m{m=$2}END{print m}' "$name.su")
        echo "$role,$cpu,$sizes,$peak" >> "$out/arm.csv"
    done
done
cat "$out/arm.csv"
