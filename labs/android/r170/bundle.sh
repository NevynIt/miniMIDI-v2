#!/bin/bash
# Run after committing source, exercise logs and the release row.
set -euo pipefail
cd "$(dirname "$0")"
target=${1:?Choose a new absolute handoff directory}
[[ "$target" == /* && ! -e "$target" ]]
bash inputs.sh
python3 verify.py
root=$(git rev-parse --show-toplevel)
revision=$(git rev-parse HEAD)
git diff --exit-code HEAD -- .
mkdir "$target"
git -C "$root" archive "$revision:labs/android/r170" |tar -x -C "$target"
printf '%s\n' "$revision" > "$target/REVISION"
mkdir -p "$target"/{assets,out/{lib,android,host}}
cp -r deps "$target/"
cp -r "${PARITY:-/mnt/data/miniMIDI-parity}/R164/baseline" "$target/"
mkdir "$target/reference" "$target/results"
cp deps/reference/{Crossing.mmp,actions.inc,Wood.wav,Dusk.wav,LICENSE.txt} "$target/reference/"
cp deps/results/baseline.sha256 "${PARITY:-/mnt/data/miniMIDI-parity}/R164/results"/{events.csv,check.txt,sanitize.txt} "$target/results/"
cp assets/index.html "$target/assets/"
cp out/{Crossing-arm64-v8a,Crossing-x86_64,controller}.apk "$target/out/"
cp -r out/lib/{arm64-v8a,x86_64} "$target/out/lib/"
cp out/android/{events.bin,take.pcm,After.mmp,Return.mmp,Reopened.mmp,Live.mmp} "$target/out/android/"
cp out/host/{events.bin,take.pcm,After.mmp} "$target/out/host/"
(cd "$target"
 python3 verify.py
 find . -type f ! -name SHA256SUMS -print0 |LC_ALL=C sort -z|xargs -0 sha256sum >SHA256SUMS
 sha256sum --quiet -c SHA256SUMS)
