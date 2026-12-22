#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
b=$(realpath "$1")
stop=/tmp/minimidi-watch-20261219/STOP
[[ ! -e "$stop" && ! -L "$stop" ]] || exit 97
ulimit -c 0
flags=(-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all)
for f in ff ffunicode; do gcc "${flags[@]}" -c "$b/stage/$f.c" -o "$b/$f.o"; done
g++ -std=c++17 -I"$b/stage" -I"$b/kit" -DMODE_stage=1 "${flags[@]}" -no-pie rehearse.cpp "$b"/{ff,ffunicode}.o -o "$b/rehearse"
for test in 0 1 2 3 4 5; do "$b/rehearse" "$test";done
