#!/bin/bash
set -eo pipefail
cd "$(dirname "$0")/.."
if ! command -v em++ >/dev/null; then source "${EMSDK:-/opt/emsdk}/emsdk_env.sh" >/dev/null; fi
mkdir -p build
node tests/parity.cjs
for test in score rehearsal; do
  em++ -std=c++17 -Iinclude src/{engine,studio}.cpp "tests/$test.cpp" -O2 \
    -sENVIRONMENT=node -sEXIT_RUNTIME=1 -sSTACK_SIZE=2097152 \
    -sWASM_ASYNC_COMPILATION=0 -o "build/$test.cjs"
  node "build/$test.cjs"
done
