#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
source env.sh
(cd "$p";sha256sum --quiet -c "$OLDPWD/pins";for i in 204 207 209 215 240; do (cd R$i;sha256sum --quiet -c SHA256SUMS);done)
/opt/emsdk/upstream/bin/clang --target=wasm32 -Oz -nostdlib -fno-builtin "${flags[@]}" "${src[@]}" demo.c -Wl,--no-entry,--export=start,--export=send_packet,--export=apply,--export=rival,--export=refuse,--export=refresh,--export=lamp,--export=field,--strip-all -o build/apc.wasm
