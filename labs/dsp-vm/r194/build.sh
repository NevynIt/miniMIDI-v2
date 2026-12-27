set -eu
cd "$(dirname "$0")"
rt=${RT:-/mnt/data/miniMIDI-parity/R159/runtime}
flags=(-O3 -ffp-contract=off -std=c++20 -I"$rt" synth.cpp "$rt/engine.cpp")
c++ "${flags[@]}" -fPIC -shared -o /tmp/r194.so
if ! command -v em++ >/dev/null;then source /opt/emsdk/emsdk_env.sh >/dev/null;fi
em++ "${flags[@]}" --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_input,_play,_voices,_footprint -o synth.wasm
