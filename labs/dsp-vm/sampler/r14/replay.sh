#!/usr/bin/env bash
# Offline only. Reference branch and private metadata are never modified.
set -euo pipefail
cd "$(dirname "$0")/../.."
d="$PWD"
b="$d/build-r14"
s="$d/build-sampler"
r="${R13:-/workspace/labs/object-store/labs/object-store/r13}"
mkdir -p "$b/r13"
cd "$b/r13"
for file in trace.csv replay.py test_replay.py buffers.csv latency.csv; do
    git -C "$r" show "f1aa73505295:labs/object-store/r13/$file" > "$file"
done
echo 'a3fa85bfa80cc931e4976d3f5a2ff654bc39ae77502c30b1a4cc39d48fdbd604  trace.csv' | sha256sum -c -
mv buffers.csv buffers.expected
mv latency.csv latency.expected
python3 -B replay.py >r13.log
python3 -B test_replay.py
cmp buffers.expected buffers.csv
cmp latency.expected latency.csv
cd "$d"
if [[ ! -e "$s/ember.inc" ]]; then bash sampler/build.sh; fi
flags=(-std=c++20 -Iinclude -Isampler -I"$s" -I"$s/host" -DDSP_CORE_ONLY=1
       -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 -DDSP_NATIVE_CHAIN=1
       -DDSP_FM_WEIGHT_BITS=15 -DDSP_FM_ROUND=1 -DR14=1 -DR12_PAGES=112)
ulimit -c 0
opts=(-O3)
if [[ "${SANITIZE:-0}" == 1 ]]; then
    opts=(-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -fno-omit-frame-pointer)
fi
c++ "${flags[@]}" "${opts[@]}" sampler/r14/model.cpp "$s/host/libdsp.a" -o "$b/model"
"$b/model"
if [[ "${1:-}" == "--private" ]]; then
    python3 -B sampler/r14/palette.py | "$b/model" "$b/r13/trace.csv" > "$b/model.csv"
    if [[ -f sampler/r14/results/model.csv ]]; then cmp "$b/model.csv" sampler/r14/results/model.csv; fi
else
    python3 -B sampler/r14/evidence.py
fi
