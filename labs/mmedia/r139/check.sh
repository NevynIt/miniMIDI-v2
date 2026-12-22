#!/usr/bin/env bash
# Run after r142/board.sh and r139/build.sh using their respective output paths.
set -euo pipefail
cd "$(dirname "$0")"
b=$1
model=$2
base=$b/labs/object-store/r138
g++ -std=c++17 -Wall -Wextra -Werror -I"$base" -I"$model" -I"$b" -I"$b/labs/dsp-vm" -I"$b/labs/mmedia/r134" -I"$b/labs/mmedia/r142" -DR134_SMALL -DR14 -DR12_PAGES=8 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -no-pie check.cpp "$base/disk.cpp" "$model"/{ff,ffunicode}.o -o "$b/check"
"$b/check"
