#!/usr/bin/env bash
# Device-free replay. Retain the timing from each local run, compare only deterministic evidence.
set -euo pipefail
cd "$(dirname "$0")/.."
require_running() { test ! -e /tmp/minimidi-watch-20261219/STOP; test ! -L /tmp/minimidi-watch-20261219/STOP; }
require_running
bash r64/prepare.sh
source r64/flags.sh
compile_trial() {
    g++ "${flags[@]}" -g "$@" r64/test.cpp r18/count.cpp "${sources[@]}"
}
mkdir -p "$b/san/results"
compile_trial -O3 -Werror -o "$b/test"
require_running
(cd "$b" && ./test)
require_running
compile_trial -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer \
    -fno-pie -no-pie -o "$b/san/test"
require_running
(cd "$b/san" && ./test short)
for name in render wave heap events; do
    cmp "$b/results/$name.csv" "$b/san/results/$name.csv"
done
bash r64/web.sh
require_running
node r64/parity.mjs
(cd "$b" && sha256sum -c ../r64/results/pcm.sha256)
for name in render wave heap events; do
    cmp "$b/results/$name.csv" "r64/results/$name.csv"
done
if [[ ${1:-} == --arm ]]; then
    bash r64/firmware.sh
    for name in arm.csv objects.csv studio.txt; do
        cmp "$b/results/$name" "r64/results/$name"
    done
fi
