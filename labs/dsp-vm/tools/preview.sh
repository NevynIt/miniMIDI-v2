#!/usr/bin/env bash
# Generate the same two tables used by the Fixed16 FM reference.
set -eo pipefail
cd "$(dirname "$0")/.."
if ! command -v em++ >/dev/null; then source /opt/emsdk/emsdk_env.sh >/dev/null; fi
mkdir -p build-sound
python3 tools/table.py build-sound/sine.inc 1 16
python3 tools/fm_table.py build-sound/fm.inc
em++ -Ibuild-sound -Iinclude -I../audio-buffers/src -std=c++20 -O3 -ffp-contract=off \
  -DDSP_CORE_ONLY=1 -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 \
  -DDSP_NATIVE_CHAIN=1 -DDSP_FM_WEIGHT_BITS=15 -DDSP_FM_ROUND=1 \
  tools/preview.cpp src/native.cpp --no-entry -sFILESYSTEM=0 -sSTACK_SIZE=524288 \
  -sSINGLE_FILE=1 -sMODULARIZE=1 -sEXPORT_ES6=1 -sENVIRONMENT=web,node -o build-sound/fm.mjs
