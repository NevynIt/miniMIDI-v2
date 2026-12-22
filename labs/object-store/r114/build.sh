#!/usr/bin/env bash
# No board access. All changes to the pinned inputs live under the build root.
set -euo pipefail
cd "$(dirname "$0")"
stop=/tmp/minimidi-watch-20261219/STOP
check_request() { [[ ! -e "$stop" && ! -L "$stop" ]] || { echo STOP; exit 97; }; }
check_request
export PYTHONDONTWRITEBYTECODE=1
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
cache=${PROBE_CACHE:-/workspace/labs/probe-hub/labs/probe-hub/build}
mkdir -p "${1:?Supply an empty build directory}"
b=$(realpath "$1")
base=7abeff13487f99edf4a90ba75ce760a6afa2f92e
mkdir "$b/source"
git -C ../../.. archive "$base" labs/lua-runtime/vendor/lua-5.4.8.tar.gz labs/apc-emulator/{performance,r66,r68} labs/usb-descriptors/{pico-drive,src,firmware,r50,r80} labs/patchbay/{include,src} labs/sequencer/{src,include} | tar -xf - -C "$b/source"
for pair in tinyusb-next:dae3f9a366bfcddbf9dcf1b48d7500286a849539 Pico-PIO-USB:b186e36bea0f3bcc2ee94ca1fa81e7f71281443a; do
  name=${pair%:*}
  mkdir "$b/$name"
  git -C "$cache/$name" archive "${pair#*:}" | tar -xf - -C "$b/$name"
done
patch -s -d "$b/tinyusb-next" -p1 < tinyusb.patch
u="$b/source/labs/usb-descriptors"
live="$b/source/labs/apc-emulator/performance"
patch -s -d "$live" -p1 < live.patch
cat >> "$live/CMakeLists.txt" <<'CMAKE'
target_sources(apc_live PRIVATE ${R114}/sim/contract.cpp)
target_link_libraries(apc_live PRIVATE hardware_spi)
CMAKE
record=$(cd "$live/.." && bash performance/roles.sh)
[[ $record =~ ^ROLES\ [0-7]{64}$ ]]
printf 'inline constexpr char kitDefinition[] = "%s";\n' "$record" >"$b/kit_roles.inc"
g++ -std=c++17 -O2 "$u"/src/{profile,main}.cpp -o "$b/profile"
"$b/profile" --midi 4 2 'miniMIDI APC' > "$b/profile.json"
python3 -c 'import json,sys; p=json.load(sys.stdin); assert not p["errors"]; print(p["header"])' <"$b/profile.json" >"$b/profile.h"
python3 "$u"/pico-drive/pack.py "$b/drive_image.h" media/START.HTM media/RECOVER.TXT --label MMLAUNCH
python3 "$u"/pico-drive/pack.py "$b/part.h" media/TEST.HTM --label SIMCARD
python3 fixture.py "$b"
for mode in absent simulated; do
  check_request
  synthetic=OFF
  if [[ "$mode" == simulated ]]; then synthetic=ON; fi
  cmake -S "$live" -B "$b/$mode" -G Ninja -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD=weact_r80 \
    -DR114="$PWD" -DR114_SIMCARD="$synthetic" -DFETCHCONTENT_FULLY_DISCONNECTED=ON \
    -DPICO_TINYUSB_PATH="$b/tinyusb-next" -DPICO_PIO_USB_PATH="$b/Pico-PIO-USB" >"$b/$mode.config" 2>&1 || { tail -30 "$b/$mode.config"; exit 1; }
  cmake --build "$b/$mode" -j4 > "$b/$mode.log" 2>&1 || { grep -E 'error:|failed|overflowed|undefined reference' "$b/$mode.log" | head -15; exit 1; }
  cp "$b/$mode/apc_live.uf2" "$b/R114-$mode.uf2"
  arm-none-eabi-size "$b/$mode/apc_live.elf"
done
check_request
(cd "$b"; sha256sum R114-*.uf2 drive_image.img simcard.img)
