#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
b=build-r159
export PYTHONPATH="${PYTHONPATH:-}:build-r132/tools"
for target in m0 m33; do
    cpu=cortex-m33
    if [[ $target == m0 ]];then cpu=cortex-m0plus;fi
    arm-none-eabi-g++ -mcpu="$cpu" -mthumb -mfloat-abi=soft -std=c++20 -Os -ffunction-sections -fdata-sections -fno-exceptions -fno-rtti \
        -Iinclude -I"$b" r159/{engine,take}.cpp -nostartfiles -Tr159/bare.ld -Wl,--gc-sections,-u,render,-u,trace,-Map,"$b/$target.map" -o "$b/$target.elf"
    arm-none-eabi-size "$b/$target.elf"
    arm-none-eabi-objcopy -O binary "$b/$target.elf" "$b/$target.bin"
    python3 -B r159/arm.py "$target"
done
