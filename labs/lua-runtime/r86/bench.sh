#!/bin/bash
# Host timing only. Memory sink, with raw digital samples retained under build-r86.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
test ! -e "$stop"
mkdir -p build-r86/timing
build-r86/host/surfaces prepare
out=build-r86/timing/runs.csv
echo 'mode,repeat,setup_ns,close_ns,setup_peak,initial,contexts,heap_peak,final,hash,edits,surface,station' >"$out"
profiles=(bare dormant parked live churn)
for round in 1 2 3; do
  for i in 0 1 2 3 4; do
    test ! -e "$stop"
    n=$(((i+2*(round-1))%5))
    exe=host
    if [[ $n == 0 ]]; then exe=bare; fi
    name=${profiles[n]}
    taskset -c "${R86_CPU:-10}" "build-r86/$exe/surfaces" "$n" "$name" "$round" |tee -a "$out"
    cmp build-r86/timing/bare-1.pcm "build-r86/timing/$name-$round.pcm"
  done
done
test ! -e "$stop"
taskset -c "${R86_CPU:-10}" build-r86/host/surface-rescue >build-r86/rescue.csv
