#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p out
for cpu in cortex-m0plus cortex-m33; do
  arm-none-eabi-g++ -std=c++17 -Os -mcpu="$cpu" -mthumb -mfloat-abi=soft \
    -Wall -Wextra -Werror -fno-exceptions -fno-rtti -ffreestanding -fstack-usage \
    -fno-unwind-tables -fno-asynchronous-unwind-tables -c cost.cpp -o "out/$cpu.o"
  arm-none-eabi-g++ -mcpu="$cpu" -mthumb -mfloat-abi=soft -nostdlib -Wl,--entry=exercise,--gc-sections \
    "out/$cpu.o" -lc -lgcc -o "out/$cpu.elf"
  arm-none-eabi-size "out/$cpu.o" "out/$cpu.elf"
  test -z "$(arm-none-eabi-nm -u "out/$cpu.elf")"
  arm-none-eabi-nm -S --size-sort "out/$cpu.o" | grep ' [bB] ' | arm-none-eabi-c++filt
  echo 'Largest static stack frames, excluding callees'
  sort -k2,2nr -t $'\t' "out/$cpu.su" | head -5
  echo 'Undefined imports'
  arm-none-eabi-nm -u "out/$cpu.o" | awk '{print $NF}' | paste -sd ' '
done
