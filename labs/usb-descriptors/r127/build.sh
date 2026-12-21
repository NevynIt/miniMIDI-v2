#!/usr/bin/env bash
# No downloads, device access, flashing or media operations.
set -euo pipefail
cd "$(dirname "$0")/.."
bash r127/pin.sh
b="$PWD/build/r127"
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
export SOURCE_DATE_EPOCH=1797811200
tiny=dae3f9a366bfcddbf9dcf1b48d7500286a849539
cache=${TINYUSB_CACHE:-/workspace/labs/probe-hub/labs/probe-hub/build/tinyusb-next}
if [[ ! -f "$b/tinyusb/$tiny" ]]; then
    mkdir -p "$b/tinyusb"
    git -C "$cache" archive "$tiny" | tar -xf - -C "$b/tinyusb"
    touch "$b/tinyusb/$tiny"
fi
# TinyUSB clears feedback AFTER close_cb, and sends the next first feedback
# BEFORE set_itf_cb. Seed only this fixed-rate private 48 kHz UAC2 build.
python3 - "$b/tinyusb/src/class/audio/audio_device.c" <<'PYTHON'
from pathlib import Path
import sys
p=Path(sys.argv[1])
s=p.read_text()
needle='audiod_fb_send(func_id, false);'
seed='audio->feedback.value = (48u << 16); // R127 first FS feedback'
assert s.count(needle)==1
if seed not in s:
    p.write_text(s.replace(needle, seed+'\n            '+needle))
PYTHON
pin=70a0412859762f747ed94b5c57eeb0b1a0072282
git show "$pin:labs/probe-hub/bringup/r9_weact.h" > "$b/r9_weact.h"
git show "$pin:labs/probe-hub/r95/handoff.json" | python3 -c '
import json,sys
records=json.load(sys.stdin)["installed"]
with open(sys.argv[1],"w") as f: json.dump({k: records[k]["uid"] for k in "AC"},f)
print("constexpr const char *ids[]={"+",".join(json.dumps(records[k]["uid"]) if k!="B" else "nullptr" for k in "ABC")+"};")
' "$b/expected.json" > "$b/ids.hpp"
g++ -std=c++17 -O2 src/{profile,main}.cpp -o "$b/profile"
for letter in A C; do
    test ! -e /tmp/minimidi-watch-20261219/STOP || exit 1
    board=pico
    if [[ $letter == A ]]; then board=r9_weact; fi
    dir="$b/$letter"
    mkdir -p "$dir"
    python3 r127/profile.py "$dir" "$letter"
    log="$dir/build.log"
    cmake -S r127 -B "$dir" -G Ninja -DPICO_BOARD="$board" -DR127_ROOT="$b" \
      -DCMAKE_BUILD_TYPE=Release -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DPICO_TINYUSB_PATH="$b/tinyusb" >"$log" 2>&1 || { tail -32 "$log"; exit 1; }
    cmake --build "$dir" -j4 >>"$log" 2>&1 || { grep -E "error:|failed|overflowed|undefined reference" "$log" | tail -26; exit 1; }
    (cd "$dir" && arm-none-eabi-size r127_?.elf && wc -c r127_?.bin && sha256sum r127_?.uf2)
done
g++ -std=c++17 -Wall -Wextra -Werror -O2 -I"$b/r120" r127/fixture.cpp -o "$b/fixture"
for letter in A C; do
    g++ -std=c++17 -Wall -Wextra -Werror -O2 -DR127_CLIENT="'$letter'" r127/client.cpp -lasound -o "$b/client-$letter"
done
