#!/usr/bin/env bash
# ARM objects only. Never boot, flash or request an interface.
set -euo pipefail
cd "$(dirname "$0")/.."
source r27/flags.sh
for cpu in cortex-m33 cortex-m0plus; do
    dir="$b/$cpu"
    mkdir -p "$dir"
    for unit in engine footprint; do
        arm-none-eabi-g++ -mcpu="$cpu" -mthumb -Os -fstack-usage -ffreestanding -fno-exceptions \
            -fno-rtti "${flags[@]}" -c "r27/$unit.cpp" -o "$dir/$unit.o"
    done
    echo "$cpu"
    arm-none-eabi-nm --radix=d --size-sort --print-size "$dir/footprint.o" | awk '$3=="B"{print $4, $2+0}'
    arm-none-eabi-size "$dir/engine.o" | awk 'NR==2{print "engine_object_text", $1}'
done
