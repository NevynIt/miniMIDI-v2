#!/usr/bin/env bash
# Full linked R08 Studio in scratch only. Measure incremental read-only drive cost.
set -euo pipefail
cd "$(dirname "$0")/.."
work=${1:?provide scratch directory}
export PATH="$PATH:/opt/emsdk/upstream/emscripten"
b="$work/link"
git -C ../.. show cc62abd4e357:labs/dsp-vm/tools/studio-trial.sh > "$work/trial.sh"
# R76's helper uses the repository root relative to a lab.
source "$work/trial.sh"
build_stock_studio
cp "$u/firmware/CMakeLists.txt" "$work/base.cmake"
for variant in tiny rich fallback; do
    require_running
    if [[ $variant == rich ]]; then
        node -e 'const fs=require("node:fs"); process.stdout.write(fs.readFileSync("r90/rich.html","utf8").replace("__PRESETS__",fs.readFileSync("r90/presets.json","utf8")).replace("__STATE__",fs.readFileSync("r90/state.json","utf8")))' > "$b/rich.htm"
    else
        cp r90/tiny.html "$b/$variant.htm"
    fi
    cp "$b/$variant.htm" "$u/firmware/REED.HTM"
    sed 's@/NOTICE.TXT")@/NOTICE.TXT" REED.HTM)@' "$work/base.cmake" > "$u/firmware/CMakeLists.txt"
    grep -q 'REED.HTM' "$u/firmware/CMakeLists.txt"
    if [[ $variant == fallback ]]; then
        # Keep the five entry points through section GC. This measures the
        # state module in the same firmware, independent of any transport.
        cp r90/controls.cpp "$u/firmware/"
        cat >> "$u/firmware/CMakeLists.txt" <<'CMAKE'
target_sources(mm_usb PRIVATE controls.cpp)
target_link_options(mm_usb PRIVATE -Wl,-u,revision,-u,value,-u,change,-u,restore,-u,turn)
CMAKE
    fi
    build_studio_image "$variant"
    for target in pico pico2; do
        python3 -c 'from pathlib import Path; import sys; assert Path(sys.argv[1]).read_bytes() in Path(sys.argv[2]).read_bytes()' \
          "$b/$variant.htm" "$u/build/$target/mm_usb_drive/drive_image.img"
    done
done
python3 r90/size.py "$b"
