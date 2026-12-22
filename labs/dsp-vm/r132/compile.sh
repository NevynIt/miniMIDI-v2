#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash r132/prepare.sh
source r132/flags.sh
arm-none-eabi-g++ "${cpp[@]}" "${arm[@]}" "${inc[@]}" -mlong-calls -ffreestanding -fstack-usage -c r132/module.cpp -o "$out/modules.o"
arm-none-eabi-objdump -r "$out/modules.o" >"$out/links.txt"
