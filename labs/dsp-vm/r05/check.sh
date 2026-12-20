#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
b=build-r05
mkdir -p "$b/native"
# Use the actual sequencer sources and binary, even after the sibling branch moves.
rev=b7df872a2384c44e292b98073bbddb7a1c6ced1c
seq=${SEQUENCER:-/workspace/labs/sequencer}
q=$b/$rev
mkdir -p "$q"
git -C "$seq" archive "$rev":labs/sequencer include src studio/project.hpp r04/project.hpp r04/fixtures |
    tar -x -C "$q"
python3 r05/prepare.py "$q"
python3 tools/table.py "$b"/sine.inc 1 16
python3 tools/fm_table.py "$b"/fm.inc
flags=(-I"$b" -Iinclude -I"$q" -I"$q"/include -std=c++20 -ffp-contract=off -DDSP_CORE_ONLY=1
       -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 -DDSP_NATIVE_CHAIN=1
       -DDSP_FM_WEIGHT_BITS=15 -DDSP_FM_ROUND=1)
sources=(r05/{test,rack}.cpp src/{native,vm,rack,program,package}.cpp
         "$q"/src/{editor,player,transport,record}.cpp)
c++ "${flags[@]}" -O2 -Wall -Wextra "${sources[@]}" -o "$b/test"
"$b/test" > "$b/native.log"
python3 r05/verify.py "$q" "$b/native.log" "$b/native"
if [[ ${NATIVE_ONLY:-0} == 0 ]]; then
    if ! command -v em++ >/dev/null; then
        source /opt/emsdk/emsdk_env.sh >/dev/null
    fi
    em++ "${flags[@]}" -O2 "${sources[@]}" -sENVIRONMENT=node -sFILESYSTEM=0 -sSTACK_SIZE=2097152 \
        -sALLOW_MEMORY_GROWTH=1 -o "$b/test.js"
    node "$b/test.js" > "$b/wasm.log"
    cmp "$b"/{native,wasm}.log
    echo "WASM (Node) and native evidence identical"
fi
if [[ ${CHECK_ARM:-0} == 1 ]]; then
    for cpu in cortex-m0plus cortex-m33; do
        arm-none-eabi-g++ -mcpu="$cpu" -mthumb -Os -std=c++20 -ffreestanding -fno-exceptions \
            -fno-rtti -I"$b" -c r05/footprint.cpp -o "$b/$cpu.o"
    done
    arm-none-eabi-size "$b"/cortex-*.o
fi
if [[ ${SANITIZE:-0} == 1 ]]; then
    c++ "${flags[@]}" -g -O1 -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all \
        "${sources[@]}" -o "$b/sanitized"
    "$b/sanitized" | cmp "$b/native.log" -
    echo "ASan and UBSan passed"
fi
diff -ru r05/results "$b/native"
echo "Committed fixtures matched"
