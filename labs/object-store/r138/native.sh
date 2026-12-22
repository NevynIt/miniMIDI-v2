#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
b=$(realpath -m "$1")
bash prepare.sh "$b"
flags=(-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -no-pie)
ulimit -c 0
for f in ff ffunicode; do gcc -std=c11 "${flags[@]}" -c "$b/$f.c" -o "$b/$f.o"; done
g++ -std=c++17 -DR14 -DR134_SMALL -DR12_PAGES=8 -I"$b" -I"$b/labs/dsp-vm" -I"$b/labs/mmedia/r134" -Wall -Wextra -Werror "${flags[@]}" disk.cpp native.cpp "$b"/{ff,ffunicode}.o -o "$b/test"
(cd "$b"; ./test)
