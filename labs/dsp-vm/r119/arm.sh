#!/usr/bin/env bash
# Cross-link only. No probe, devices, media, upload, or live measurements.
set -euo pipefail
cd "$(dirname "$0")/.."
bash r119/prepare.sh
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
out=$PWD/build-r119/arm
pin=$out/pins
mkdir -p "$pin"
# Check the payload of the two bare worker declarations as an integrator
# would use them, outside the diagnostic station and without its constructor.
arm-none-eabi-g++ -mcpu=cortex-m0plus -mthumb -std=c++17 -O3 -fno-exceptions -fno-rtti \
  -I r119 -I build-r119/labs/audio-buffers/r120 -x c++ -c - -o "$out/endpoints.o" <<'CPP'
#include "workers.hpp"
r119::Endpoint<r119::Bravo> octave;
r119::Endpoint<r119::Charlie> echo;
CPP
arm-none-eabi-nm -S "$out/endpoints.o"
git -C ../.. show 70a041285976:labs/probe-hub/r95/handoff.json | python3 -c '
import json,sys
records=json.load(sys.stdin)["installed"]
print("constexpr const char *ids[]={"+",".join(json.dumps(records[k]["uid"]) for k in "ABC")+"};")
' > "$pin/ids.hpp"
# Use R120's exact clock, bus, identity, watchdog and recovery shell. No
# optional I2C job or D image. Replace its synthetic worker and stats labels.
python3 - "$pin" <<'PY'
from pathlib import Path
import re,sys
src=Path('build-r119/labs/audio-buffers/r120/panel.cpp').read_text()
src=src.replace('"fixture.hpp"','"station.hpp"').replace('fixture::Station<Here>','r119::Station<Here>')
src=src.replace('"R120 %c','"R119 %c').replace('fixture=R120','fixture=R119')
src=src.replace('(*s && (Here != Role::A || strcmp(s, " load") || n < 100))','*s')
src=src.replace('#elif R120_ROLE == 3','#endif\n#if R120_ROLE == 3')
src=re.sub(r'#if R120_ROLE == 0\n.*?#endif\n','',src,flags=re.S)
src=src.replace('    send(usb, "end %c',r'''#if R120_ROLE == 0
    send(usb, "digital hash=%08lx clips=%lu drops=%u hits=%u\n", station.mixHash, station.clips,
         station.source.drops, station.source.hits);
#elif R120_ROLE == 1
    send(usb, "octave strikes=%lu steals=%lu losses=%lu\n", station.endpoint.worker.strikes,
         station.endpoint.worker.steals, station.endpoint.worker.losses);
#elif R120_ROLE == 2
    send(usb, "echo frames=%u\n",station.endpoint.worker.tail());
#endif
    send(usb, "end %c''')
assert 'load.' not in src and 'r119::Station' in src and 'station.mixHash' in src
(Path(sys.argv[1])/'station.cpp').write_text(src)
PY
for board in r9_weact pico; do
    [[ ! -e /tmp/minimidi-watch-20261219/STOP && ! -L /tmp/minimidi-watch-20261219/STOP ]]
    d="$out/$board"
    cmake -S r119 -B "$d" -G Ninja -DPICO_BOARD="$board" -DR119_PINS="$pin" \
      -DCMAKE_BUILD_TYPE=Release -DFETCHCONTENT_FULLY_DISCONNECTED=ON > "$d.config" 2>&1 ||
      { tail -25 "$d.config"; exit 1; }
    cmake --build "$d" --parallel "${JOBS:-5}" > "$d.log" 2>&1 ||
      { grep -E 'error:|failed|overflowed|undefined reference' "$d.log" | head -15; exit 1; }
    arm-none-eabi-size "$d"/r119_?.elf
done
