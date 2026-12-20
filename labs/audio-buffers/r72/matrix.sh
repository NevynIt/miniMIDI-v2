#!/bin/bash
# Six ordered pairs. Each arm uses a fresh UART command and a finite flight.
set -euo pipefail
cd "$(dirname "$0")/.."
claim=${1:?live R72 claim}
pass=${2:?unique pass name}
[[ $pass =~ ^[a-z0-9]+$ ]]
dir=build/r72/"$pass"
mkdir -p build/r72
mkdir "$dir"
shift 2
for group in sync timing faults; do
    case "$group" in
        sync) modes=(missed exact aligned interval novote lost);;
        timing) modes=(g0 g8 g16 g32 invert toggle);;
        faults) modes=(missing repeat invalid starve low high);;
    esac
    for direction in forward reverse; do
        flags=()
        if [[ $direction == reverse ]]; then flags+=(--reverse); fi
        log=$dir/$group-$direction.log
        echo "$log"
        python3 -Bu r71/run.py --r72 "$claim" "${flags[@]}" "$@" "${modes[@]}" >"$log" 2>&1 || { tail -14 "$log"; exit 1; }
        tail -1 "$log"
    done
done
