#!/usr/bin/env bash
# After running the full tests, stage only the verified runtime, examples and fixtures.
set -euo pipefail
cd "$(dirname "$0")/.."
dest=${1:?pass an unused absolute destination}
[[ "$dest" == /* && ! -e "$dest" ]]
git diff --quiet HEAD -- r160 src include/mini studio/project.hpp
b=build/r160
cmp r160/tape.hpp "$b/runtime/tape.hpp"
cmp r160/mm160.hpp "$b/runtime/mm160.hpp"
cmp r160/follow.hpp "$b/runtime/follow.hpp"
for file in example.cpp check.cpp files.cpp follow.cpp smoke.sh verify.py wasm.cjs bare.ld arm.py; do
  cmp "r160/$file" "$b/$file"
done
for file in controls.csv trace.csv restart.csv follow.txt; do
  cmp "r160/evidence/$file" "$b/results/$file"
  cmp "r160/evidence/$file" "$b/asan/$file"
done
cmp "$b/results/relay.wav" "$b/asan/relay.wav"
stage=$(mktemp -d "$(dirname "$dest")/.r160-XXXXXXXX")
trap 'rm -rf "$stage"' EXIT
cp -R "$b"/{runtime,rack,apc,example.cpp,files.cpp,check.cpp,follow.cpp,smoke.sh,verify.py,wasm.cjs,bare.ld,arm.py,CMakeLists.txt} "$stage/"
cp -R r160/{README.md,evidence} "$stage/"
mkdir "$stage/reference"
cp -R "$b/results"/{sections,ref.bin,relay.wav,full.pcm,reload.pcm,take.wasm,demo,follow.cjs} "$stage/reference/"
printf 'labs/sequencer %s\n' "$(git rev-parse HEAD)" > "$stage/REVISION"
(
  cd "$stage"
  node wasm.cjs reference
  find . -type f ! -name SHA256SUMS -print0 | LC_ALL=C sort -z | xargs -0 sha256sum > SHA256SUMS
  sha256sum -c --quiet SHA256SUMS
)
mv -T "$stage" "$dest"
sha256sum "$dest/SHA256SUMS"
