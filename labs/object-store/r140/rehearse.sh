#!/bin/bash
# After build.sh OUT prepare. No access to USB.
set -euo pipefail
b=$(realpath "$1/prepare")
model="$b/model"
mkdir -p "$model"
base="$b/labs/object-store/r138"
sed -e '/^int main(/,$d' -e 's/^static void trial/[[maybe_unused]] static void trial/' "$base/native.cpp" > "$model/model.hpp"
sed 's/\.init(true)/.init(false)/g;s/g.hint == expected/g.need == 110/;s/Protected FAT32/Protected FAT16/' "$b/labs/mmedia/r139/check.cpp" > "$model/check.cpp"
san=(-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -no-pie)
for f in ff ffunicode; do gcc -std=c11 "${san[@]}" -c "$b/$f.c" -o "$model/$f.o"; done
for src in "$model/check.cpp" "$b/labs/mmedia/r142/card.cpp"; do
g++ -std=c++17 -Wall -Wextra -Werror -I"$base" -I"$model" -I"$b" -I"$b/labs/dsp-vm" -I"$b/labs/mmedia/r134" -I"$b/labs/mmedia/r142" -DR134_SMALL -DR14 -DR12_PAGES=8 "${san[@]}" "$src" "$base/disk.cpp" "$model"/{ff,ffunicode}.o -o "$b/check"
"$b/check"
done
mkdir -p "$model/pico"
touch "$model/pico/multicore.h"
g++ -std=c++17 -DR134_SMALL -DR14 -DR12_PAGES=8 -I"$base" -I"$model" -I"$b" -I"$b/labs/dsp-vm" -I"$b/labs/mmedia/r134" "${san[@]}" faults.cpp -o "$model/faults"
"$model/faults"
