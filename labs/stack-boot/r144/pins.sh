#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
test ! -e /tmp/minimidi-watch-20261219/STOP
mkdir -p build
git -C ../../.. archive a1457522b30f labs/dsp-vm/r119 | tar -x -C build --strip-components=2
cd build
sed -i 's|git -C ../.. archive|git -C ../../../.. archive|' r119/prepare.sh
bash r119/prepare.sh
git show 70a041285976:labs/probe-hub/r95/handoff.json | python3 -c '
import json,sys
records=json.load(sys.stdin)["installed"]
print("constexpr const char *ids[]={"+",".join(json.dumps(records[k]["uid"]) for k in "ABC")+"};")
' >ids.hpp
git show 1b4f3c53da26:labs/audio-buffers/r120/pico.hpp >build-r119/labs/audio-buffers/r120/pico.hpp
