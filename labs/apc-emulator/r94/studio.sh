#!/usr/bin/env bash
# A separate copy of the exact R76/R90 Studio baseline. Nothing deployed.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
[[ ! -e $stop && ! -L $stop ]] || exit 97
export PATH="$PATH:/opt/emsdk/upstream/emscripten"
b=$PWD/build/r94/studio
mkdir -p "$b"
git -C ../.. show cc62abd4e357:labs/dsp-vm/tools/studio-trial.sh > "$b/trial.sh"
source "$b/trial.sh"
build_stock_studio
require_running
# Link against Studio's own DSP kernels. Keep the sampler's frozen Fx helper
# distinct from the otherwise equivalent Studio Fx implementation.
cat >> "$u/firmware/CMakeLists.txt" <<CMAKE
set(trio "$PWD/r94/engine.cpp")
target_sources(mm_usb PRIVATE "\${trio}" "$PWD/build/r94/labs/mmedia/r90/controls.cpp")
set_source_files_properties("\${trio}" PROPERTIES
    INCLUDE_DIRECTORIES "$PWD/build/r94;$PWD/../dsp-vm/sampler"
    COMPILE_DEFINITIONS "R12_PAGES=16;studio=r94_studio"
    COMPILE_OPTIONS "-Os;-fstack-usage")
target_link_options(mm_usb PRIVATE -Wl,-u,startReed,-u,perform,-u,readback,-u,renderReed,-u,led)
CMAKE
build_studio_image trio
python3 r94/size.py "$b"
