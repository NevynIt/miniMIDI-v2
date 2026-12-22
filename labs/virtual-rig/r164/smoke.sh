#!/usr/bin/env bash
# Verify packaged binaries in a scratch directory without changing the export.
set -eu
cd "$(dirname "$0")"
sha256sum --quiet -c SHA256SUMS
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
cp -r reference results *.cjs inspect_project.py "$d"
cp -r bin "$d/build"
cd "$d"
(cd build; ./check ../reference/Crossing.mmp 48)
sha256sum --quiet -c results/baseline.sha256
node wasm.cjs
node bridge.cjs
cmp reference/After.mmp build/After.mmp
cmp reference/Return.mmp build/Return.mmp
build/check build/Return.mmp
python3 inspect_project.py
cmp reference/Crossing.wav build/Crossing.wav
