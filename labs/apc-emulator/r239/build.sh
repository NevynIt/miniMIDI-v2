#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
source env.sh
(cd "$p";sha256sum --quiet -c "$OLDPWD/pins";for i in 204 207 210 224; do (cd R$i;sha256sum --quiet -c SHA256SUMS);done)
/opt/emsdk/upstream/bin/clang --target=wasm32 -Oz -nostdlib -fno-builtin "${flags[@]}" "${src[@]}" demo.c -Wl,--no-entry,--export=start,--export=send,--export=readout,--strip-all -o build/mapper.wasm
