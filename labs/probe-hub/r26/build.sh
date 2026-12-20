#!/usr/bin/env bash
# Offline only. No deployment, network, device access or audio backend.
set -eo pipefail
cd "$(dirname "$0")/.."
if ! command -v em++ >/dev/null; then source /opt/emsdk/emsdk_env.sh >/dev/null; fi
set -u
python3 r26/prepare.py
b=build/r26
flags=(-I"$b" -std=c++20 -O3 -ffp-contract=off -fno-exceptions -fno-rtti -Wall -Wextra -Werror)
wasm=(-sSTANDALONE_WASM=1 -sFILESYSTEM=0 -sMALLOC=none -sINITIAL_MEMORY=2097152 -mbulk-memory --no-entry)
exports=_capture,_points,_rows,_events,_drops,_levels,_bins,_retained
em++ "${flags[@]}" r26/api.cpp "${wasm[@]}" -sEXPORTED_FUNCTIONS="$exports" -o "$b/inspector.wasm"
em++ "${flags[@]}" -DR26_TIMING r26/api.cpp "${wasm[@]}" \
    -sEXPORTED_FUNCTIONS="$exports,_warm,_begin_run,_tick,_digest,_complete,_analyze" -o "$b/timing.wasm"
g++ "${flags[@]}" -DR26_TIMING r26/api.cpp -fPIC -shared -o "$b/ref.so"
g++ "${flags[@]}" -DR26_TIMING r26/api.cpp r26/time.cpp -o "$b/time"
