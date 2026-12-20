#!/bin/bash
# Last image. One launch per full direction matrix or interruption series.
set -euo pipefail
cd "$(dirname "$0")/.."
claim=${1:?live R72 claim}
shift
mkdir -p build/r72
for series in "$@"; do
    flags=()
    if [[ $series == *reverse ]]; then flags+=(--reverse); fi
    case "$series" in
        loaded-forward)
            args=(r71/run.py --load missed exact aligned interval novote lost);;
        final-forward|final-reverse)
            args=(r71/run.py "${flags[@]}" missed exact aligned interval novote lost
                  g0 g8 g16 g32 invert toggle missing repeat invalid starve low high);;
        interrupt-forward|interrupt-reverse)
            args=(r72/interruptions.py "${flags[@]}");;
        *) exit 2;;
    esac
    log=build/r72/$series.log
    echo "$log"
    test ! -e "$log"
    python3 -Bu "${args[0]}" --r72 "$claim" "${args[@]:1}" >"$log" 2>&1 || { tail -14 "$log"; exit 1; }
    tail -1 "$log"
done
