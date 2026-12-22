#!/bin/bash
# Checked-in digital references are independent of scratch paths.
set -euo pipefail
cd "$(dirname "$0")"
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
mode=${1:-asan}
case "$mode" in asan|release) ;; *) exit 2 ;; esac
if [[ -d deps ]]; then
  cp -R deps/. "$d/"
else
  bash inputs.sh "$d"
  bash fat.sh "$d"
fi
bash smoke.sh all
bash suite.sh "$d" "$mode" | tee "$d/integration.txt"
cmp results/integration.txt "$d/integration.txt"
bash exchange.sh "$d" "$mode" | tee "$d/exchange.txt"
cmp results/exchange.txt "$d/exchange.txt"
if [[ -d projects ]]; then
  for project in Full USB Relay Return; do
    cmp "projects/$project.mmp" "$d/$mode/$project.mmp"
  done
fi
echo "All storage and exchange references match."
