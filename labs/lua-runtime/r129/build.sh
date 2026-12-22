#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash r129/inputs.sh
source r129/flags.sh
objects=()
for file in "${engine[@]}"; do
  object="$b/$(basename "$file").o"
  g++ "${flags[@]}" -O2 -c "$file" -o "$object"
  objects+=("$object")
done
function build_trial {
  test ! -e /tmp/minimidi-watch-20261219/STOP
  g++ "${flags[@]}" -O2 "r129/$1.cpp" "${objects[@]}" -o "$b/$1"
}
build_trial export
"$b/export" >"$b/learned.hpp"
if [[ ${1:-} == --export ]]; then
  cp "$b/learned.hpp" r129/
  cp "$b/turns.csv" r129/results/
  exit 0
fi
cmp "$b/learned.hpp" r129/learned.hpp
cmp "$b/turns.csv" r129/results/turns.csv
build_trial check
"$b/check" >"$b/report.txt"
cat "$b/report.txt"
build_trial bridge
