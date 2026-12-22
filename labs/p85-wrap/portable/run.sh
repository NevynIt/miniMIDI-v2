#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p out
cxx=${CXX:-g++}
flags=(-std=c++17 -Wall -Wextra -Werror -pedantic -fno-exceptions -fno-rtti)
em=${EMXX:-/opt/emsdk/upstream/emscripten/em++}
"$cxx" --version | head -1
node --version
"$cxx" "${flags[@]}" -Os example.cpp -o out/example
out/example
"$cxx" "${flags[@]}" -O2 tests.cpp -o out/tests
out/tests
"$cxx" "${flags[@]}" -O2 bench.cpp -o out/bench
out/bench
"$cxx" "${flags[@]}" -O2 trace.cpp -o out/trace
node compare.cjs out generate
out/trace <out/actions.txt >out/trace.txt
node compare.cjs
if [ "${1:-}" = native ]; then exit 0; fi
"$cxx" "${flags[@]}" -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie tests.cpp -o out/sanitize
out/sanitize >out/sanitize.txt
echo 'ASan + UBSan passed'
node feedback.cjs
"$em" --version | head -1
"$em" "${flags[@]}" -Os -sENVIRONMENT=node -sWASM_ASYNC_COMPILATION=0 trace.cpp -o out/trace.js
node out/trace.js <out/actions.txt >out/wasm.txt
cmp out/wasm.txt out/trace.txt
echo 'Native and WebAssembly traces byte-identical'
node exchange.cjs
bash pocket.sh
node polling.cjs
arm-none-eabi-g++ --version | head -1
bash arm.sh
sha256sum ../wrap.js ../web/index.html out/actions.txt out/trace.txt out/performance.wav
