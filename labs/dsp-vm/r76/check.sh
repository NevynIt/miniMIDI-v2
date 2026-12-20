#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
running() { test ! -e /tmp/minimidi-watch-20261219/STOP; test ! -L /tmp/minimidi-watch-20261219/STOP; }
running
bash r76/prepare.sh
source r64/flags.sh
out="$PWD/build-r76"
mkdir -p "$out/sanitized/results"
compile() { g++ "${flags[@]}" -Werror -Ibuild-r76 "$@" r76/test.cpp "${sources[@]}"; }
compile -O3 -o "$out/test"
(cd "$out"; ./test)
running
compile -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer \
    -no-pie -fno-pie -o "$out/sanitized/test"
(cd "$out/sanitized"; ./test quick)
running
bash r76/web.sh --prepared
node r76/parity.mjs
(cd "$out/sanitized"; sha256sum --quiet -c ../results/pcm.sha256)
for input in render.csv trace.csv withdraw.csv; do
    cmp "$out/results/$input" "$out/sanitized/results/$input"
done
if [[ ${1:-} == --arm ]]; then
    bash r76/firmware.sh
    for input in arm.csv studio.txt objects.csv; do cmp "$out/results/$input" "r76/results/$input"; done
fi
if [[ ${1:-} != --generate ]]; then
    for input in events.json pcm.sha256 render.csv trace.csv withdraw.csv; do cmp "$out/results/$input" "r76/results/$input"; done
fi
