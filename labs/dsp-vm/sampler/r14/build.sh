#!/usr/bin/env bash
# Build only. No USB, flash, probe or card access.
set -euo pipefail
cd "$(dirname "$0")/../.."
b="$PWD/build-r14"
if [[ ! -e build-sampler/ember.inc ]]; then bash sampler/build.sh; fi
board="${1:-pico}"
case "$board" in
    pico) slots=56 ;;
    pico2) slots=112 ;;
    *) exit 2 ;;
esac
cmake -S sampler/pico -B "$b/$board" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DPICO_BOARD="$board" -DR12_USB=OFF -DR14=ON -DR12_PAGES="$slots"
cmake --build "$b/$board" -j6
arm-none-eabi-size "$b/$board/r12.elf"
