#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
dest=${1:-/mnt/data/miniMIDI-parity/R156}
rev=$(git rev-parse HEAD)
git diff --exit-code HEAD -- . ../wrap.js ../web/index.html ../render.cjs
cmp evidence/report.txt out/report.txt
cmp evidence/split.p85 out/split.p85
cmp evidence/performance.txt out/performance.txt
mkdir -p "$dest"
git -C ../../.. archive "$rev":labs/p85-wrap portable README.md render.cjs wrap.js web/index.html | tar -x -C "$dest"
git show "$rev":LICENSE >"$dest/LICENSE"
mkdir -p "$dest/portable/out"
cp -R out/{example,trace,trace.js,trace.wasm,tests,bench,pocket,pocket-render,performance.wav,actions.txt,performance.txt,feedback.txt,trace.txt,take.txt,split.p85,report.txt,cortex-*.elf,cortex-*.su} "$dest/portable/out/"
printf 'labs/p85-wrap %s\nUse portable/p85.hpp and portable/profile.hpp. See portable/README.md.\n' "$rev" >"$dest/REVISION.txt"
(cd "$dest" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum >SHA256SUMS)
