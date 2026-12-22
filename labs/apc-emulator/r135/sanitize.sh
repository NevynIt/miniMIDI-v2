#!/usr/bin/env bash
# Run after native.sh. Both binaries render to memory only.
set -euo pipefail
cd "$(dirname "$0")/.."
source r135/flags.sh
out=build/r135
checks=(-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all -no-pie)
g++ "${flags[@]}" "${checks[@]}" r135/replay.cpp "${stock[@]}" -o "$out/check"
"$out/check" "$out/check.json" > "$out/sanitizer.log"
cmp "$out/check.json" web/r135/replay.json
g++ "${flags[@]}" "${direct[@]}" "${checks[@]}" r135/direct.cpp "${stock[@]}" -o "$out/check_direct"
"$out/check_direct" >> "$out/sanitizer.log"
echo "Native replay and R134 direct parser passed ASan + UBSan"
