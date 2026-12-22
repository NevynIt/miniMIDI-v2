#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
source r132/flags.sh
stop_check
python3 r132/score.py
g++ "${cpp[@]}" "${inc[@]}" ${EXTRA:-} r132/{test,fixed,snapshot,latency}.cpp "$os/r91/media.cpp" \
    "$out"/{ff,ffunicode,platform_util,sha256}.o -pthread -Wl,--gc-sections -o "$out/test"
stop_check
cd "$out"
./test | tee host.txt
cat latency.csv
sha256sum concert.pcm catalogue.pcm trace.csv
cd ..
python3 r132/memory.py
