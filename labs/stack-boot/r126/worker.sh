#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
python3 -B ../r104/setup.py
python3 -B - <<'PY'
from pathlib import Path
src=Path('../r104/endpoints.cpp').read_text()
assert src.count('tx=compose(rx,generation);')==1
Path('build/worker.cpp').write_text('#include "gaps.hpp"\n'+src.replace('tx=compose(', 'tx=gaps::respond('))
PY
cmake -S . -B build/pico -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/pico -j4
arm-none-eabi-size build/pico/gaps.elf
sha256sum build/pico/gaps.uf2
../../probe-hub/bringup/delta check build/pico/gaps.uf2
