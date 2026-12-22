#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
if ! command -v emcmake >/dev/null; then source "${EMSDK:-/opt/emsdk}/emsdk_env.sh"; fi
mkdir -p dist
cp NOTICE.md ../../LICENSE dist/
for mode in FLOAT32 FIXED16 FIXED32 FLOAT64; do
  dir=build-wasm-$mode
  emcmake cmake -S . -B "$dir" -G Ninja -DCMAKE_BUILD_TYPE=Release -DDSP_ARITHMETIC="${mode%??}" -DDSP_PRECISION="${mode: -2}" -DDSP_PHASE_BITS="${DSP_PHASE_BITS:-32}"
  cmake --build "$dir"
  cp "$dir/engine.wasm" "dist/$mode.wasm"
done
tools/tide.sh
bash sampler/build.sh
python3 r05/view.py --recorded
python3 r16/view.py
python3 r33/view.py
python3 spread/view.py
bash r27/build.sh --web
python3 r27/page.py --web
bash r18/web.sh
bash r17/integration.sh --web
bash r35/web.sh
bash r64/web.sh
bash r70/web.sh
bash r76/web.sh
bash r99/web.sh
bash r119/web.sh
bash r132/web.sh
bash r128/web.sh
bash tools/preview.sh
python3 tools/web_assets.py
