#!/usr/bin/env bash
# Build the same constexpr selector for the desktop test and the USB roles page.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/r50
"${CXX:-c++}" -std=c++20 -Wall -Wextra -Werror r50/selector.cpp -o build/r50/selector
build/r50/selector
"${WASM_CXX:-/opt/emsdk/upstream/bin/clang++}" --target=wasm32 -nostdlib -Oz -std=c++20 \
    -Wl,--no-entry,--export=select_role,--strip-all r50/selector.cpp -o build/r50/role.wasm
# Inline the small module so the static lab server needs no new routes.
module=$(base64 -w0 build/r50/role.wasm)
if [[ ${1:-} == --update ]]; then
    sed -i "s|^const roleCode = .*|const roleCode = \"$module\";|" web/app.js
fi
grep -Fqx "const roleCode = \"$module\";" web/app.js || {
    echo 'Rebuild the selector with r50/selector.sh --update'
    exit 1
}
echo 'Selector passed. Embedded WebAssembly matches roles.hpp.'
