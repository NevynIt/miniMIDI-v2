#!/usr/bin/env bash
# Offline only. Scratch products stay under build/r120.
set -euo pipefail
cd "$(dirname "$0")/.."
out="$PWD/build/r120"
mkdir -p "$out"
checkpoint() {
    if [[ -e /tmp/minimidi-watch-20261219/STOP ]]; then echo STOP >&2; exit 1; fi
}
checkpoint
flags=(-std=c++17 -Wall -Wextra -Werror -pedantic)
san=(-O1 -g -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all)
for test in vectors endpoints stations clocks listen; do
    checkpoint
    g++ "${flags[@]}" "${san[@]}" "r120/$test.cpp" -o "$out/$test-san"
done
"$out/vectors-san" "$out/signed.bin"
cmp "$out/signed.bin" r120/results/signed.bin
"$out/endpoints-san"
"$out/stations-san" 1024
gzip -cd r97/results/bar.s16le.gz | "$out/listen-san" >"$out/listen.txt"
cmp "$out/listen.txt" r120/results/listen.txt
echo 'Native playback, worker dropout, restart and reverse samples match'
checkpoint
g++ "${flags[@]}" -O3 r120/stations.cpp -o "$out/stations"
"$out/stations" 16000
"$out/stations"
checkpoint
"$out/clocks-san"
checkpoint
bash r120/arm.sh >"$out/arm.log" 2>&1 || { tail -30 "$out/arm.log"; exit 1; }
python3 -B r120/pins.py
checkpoint
bash r120/budget.sh >"$out/budget.log" 2>&1 || { tail -30 "$out/budget.log"; exit 1; }
python3 -B r120/resources.py
checkpoint
bash r120/wasm.sh
