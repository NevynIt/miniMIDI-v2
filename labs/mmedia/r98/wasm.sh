#!/usr/bin/env bash
# Compile just the bank reader, with no Emscripten runtime or host imports.
set -euo pipefail
cd "$(dirname "$0")"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
"${WASM_CXX:-/opt/emsdk/upstream/bin/clang++}" --target=wasm32 -std=c++17 -Oz \
  -nostdlib -mbulk-memory -Wall -Wextra -Werror -fno-exceptions -fno-rtti \
  -Wl,--no-entry,--strip-all,--export=buffer,--export=load,--export=frames,--export=root,--export=pcm \
  web.cpp -o "$work/read.wasm"
echo '// Generated from web.cpp and mmb1.hpp by bash r98/wasm.sh.'
printf 'export default "'
base64 -w0 "$work/read.wasm"
echo '";'
