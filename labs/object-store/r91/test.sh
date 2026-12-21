#!/bin/bash
# Called with the same private build root as R65. Keep the replay temporary.
set -euo pipefail
umask 077
cd "$(dirname "$0")"
out=$(realpath "$1")
stop=/tmp/minimidi-watch-20261219/STOP
running(){ [[ ! -e $stop && ! -L $stop ]] || exit 97; }
running
if [[ ! -e "$out/r65/results.json" ]];then
    [[ -e "$out/r65/night.img" ]] || bash ../r65/build.sh "$out"
    python3 -B ../r65/rehearse.py "$out/r65"
    cmp "$out/r65/results.json" ../r65/results.json
    node ../r65/parity.cjs "$out/r65"
    cmp "$out/r65/replay.jsonl" ../r65/replay.jsonl
fi
running
if [[ ${2:-} != --replay ]];then bash build.sh "$out";fi
running
python3 -B check.py "$out" paged.so
mv "$out/r91/parity.json" "$out/r91/paged.json"
python3 -B check.py "$out"
cmp "$out/r91/paged.json" "$out/r91/parity.json"
node parity.cjs "$out"
running
