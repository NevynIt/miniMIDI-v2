#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash r118/inputs.sh
source r118/flags.sh
g++ "${flags[@]}" -O2 r118/example.cpp "${engine[@]}" -o "$b/example"
node r118/verify.mjs
cmp "$b/events.txt" r118/results/events.txt
cmp "$b/transcript.txt" r118/results/transcript.txt
cmp "$b/detached.txt" r118/results/detached.txt
