set -eu
cd "$(dirname "$0")"
export PATH="$PATH:/opt/emsdk/upstream/emscripten"
em++ -std=c++17 -I../include -O3 -fno-exceptions -fno-rtti bridge.cpp ../src/{editor,record,player,transport}.cpp --no-entry -sSTANDALONE_WASM -sFILESYSTEM=0 -sSTACK_SIZE=65536 -sINITIAL_MEMORY=1048576 -sEXPORTED_FUNCTIONS=_begin,_pattern,_add,_run,_data,_bytes -o clock.wasm
