#!/usr/bin/env bash
# Run in the sequencer lab. Sources under the integration snapshot are read-only.
set -euo pipefail
cd "$(dirname "$0")/.."
base="${1:-/workspace/labs/usb-descriptors/labs/usb-descriptors/ensemble}"
player="$base/sequencer"
dest=build/studio
mkdir -p "$dest"
common=(-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2)
small=(-I"$player/include" -I"$player/examples" -I"$base" -Istudio)
sources=("$player"/src/*.cpp "$player"/examples/grooves.cpp)
compiler="${CXX:-g++}"
"$compiler" "${common[@]}" "${small[@]}" "${sources[@]}" studio/tests/project.cpp -o "$dest/project"
"$dest/project"
"$compiler" "${common[@]}" "${small[@]}" "${sources[@]}" studio/tests/performance.cpp -o "$dest/train"
"$compiler" "${common[@]}" -DSOLO -Iinclude -Iexamples -Ipico -Iensemble -I../usb-descriptors/src \
  src/{transport,editor,record,player}.cpp examples/grooves.cpp studio/tests/performance.cpp -o "$dest/solo"
"$dest/solo" > "$dest/solo.log"
"$dest/train" > "$dest/train.log"
"$dest/train" batch > "$dest/batch.log"
"$dest/train" batch preloaded > "$dest/preloaded.log"
cmp "$dest/solo.log" "$dest/train.log"
cmp "$dest/train.log" "$dest/batch.log"
cmp "$dest/train.log" "$dest/preloaded.log"
echo "Night Train matched all $(wc -l < "$dest/train.log") original events, 1 ms, batched and preloaded"

if command -v arm-none-eabi-g++ >/dev/null; then
  arm-none-eabi-g++ -std=c++20 -mcpu=cortex-m0plus -mthumb -Os -fstack-usage -ffunction-sections \
    -fdata-sections -fno-rtti -fno-exceptions "${small[@]}" -c studio/tests/budget.cpp -o "$dest/budget.o"
  arm-none-eabi-size "$dest/budget.o"
  grep -E '::save\(|::load\(|::arrange\(' "$dest/budget.su"
fi
if [[ "${NATIVE_ONLY:-0}" == 0 ]]; then
  "$compiler" "${common[@]}" "${small[@]}" "${sources[@]}" studio/tests/wire.cpp -o "$dest/wire"
  shell="$base/../studio/stage.html"
  [[ -f "$shell" ]] || shell="$base/stage.html"
  browser="${PY_BROWSER:-/opt/browser-venv/bin/python}"
  [[ -x "$browser" ]] || browser=python3
  "$browser" studio/tests/page.py "$shell"
fi
