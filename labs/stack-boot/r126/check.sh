#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
python3 -B prepare.py
flags=(-std=c++17 -Wall -Wextra -Werror -Ibuild -I../r104)
for f in reflection blind test;do
    g++ "${flags[@]}" -O2 "$f.cpp" -o "build/$f"
done
build/test | tee build/dry.txt
diff -u results/dry.txt build/dry.txt
python3 -B blind.py >build/blind.json
head -3 build/blind.json
g++ "${flags[@]}" -O1 -fsanitize=undefined,address -fno-sanitize-recover=all -no-pie test.cpp -o build/safe
build/safe >build/safe.txt
diff -u results/dry.txt build/safe.txt
source /opt/emsdk/emsdk_env.sh >/dev/null
em++ "${flags[@]}" -Oz web.cpp --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_soundInput,_haloTrack,_evaluate -o build/gaps.wasm
node wasm.cjs
cmp build/gaps.wasm results/gaps.wasm
arm-none-eabi-g++ -mcpu=cortex-m33 -mthumb -std=c++17 -I../r104 -Wall -Wextra -Werror -Os -c alpha.cpp -o build/alpha.o
arm-none-eabi-size build/alpha.o
