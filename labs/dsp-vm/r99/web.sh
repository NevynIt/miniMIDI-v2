#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash r99/prepare.sh
source r99/flags.sh
python3 - <<'PY'
from pathlib import Path
out=Path('build-r99')
bank=(out/'bank/stage/BANK.BIN').read_bytes()
(out/'image.hpp').write_text('const uint8_t stageImage[] = {' + ','.join(map(str,bank))+'};\n')
PY
[[ ! -e /tmp/minimidi-watch-20261219/STOP ]]
if ! command -v em++ >/dev/null; then source /opt/emsdk/emsdk_env.sh >/dev/null; fi
em++ "${flags[@]}" -Ibuild-r99 -O3 -sSTANDALONE_WASM=1 -sFILESYSTEM=0 --no-entry \
    -sSTACK_SIZE=131072 -sINITIAL_MEMORY=2097152 r99/concert.cpp "${stock[@]}" -o build-r99/r99.wasm
