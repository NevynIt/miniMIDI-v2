#!/usr/bin/env bash
# Host only. Pass 'sanitize' for ASan and UBSan.
set -euo pipefail
cd "$(dirname "$0")/.."
bash r119/prepare.sh
source r119/flags.sh
out=$PWD/build-r119
opt=(-O3)
if [[ ${1:-} == sanitize ]]; then
    opt=(-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -no-pie)
fi
test_case() {
    [[ ! -e /tmp/minimidi-watch-20261219/STOP && ! -L /tmp/minimidi-watch-20261219/STOP ]]
    local name=$1 std=$2
    shift 2
    g++ -std="c++$std" "${flags[@]}" "${opt[@]}" "r119/$name.cpp" "$@" -o "$out/$name"
    "$out/$name"
}
test_case check 17
test_case boundaries 20
test_case stress 20 > "$out/stress.txt"
cat "$out/stress.txt"
test_case tail 17 > "$out/tail.csv"
test_case measure 20 "${live[@]}" > "$out/stems.csv" 2> "$out/fixture.txt" || { cat "$out/fixture.txt"; exit 1; }
cat "$out/fixture.txt"
if [[ ${1:-} != sanitize ]]; then test_case timing 20 "${live[@]}" > "$out/host.csv"; fi
for f in stems.csv tail.csv fixture.txt stress.txt; do
    cmp "r119/results/$f" "$out/$f"
done
