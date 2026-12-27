#!/bin/bash
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"
base=${R204:-/mnt/data/Firmware/R204}
out=${OUT:-../build/r209}
mkdir -p "$out"
grep -q '1ce55d19b1374744b0a157f0f4a245b5cda60c47' "$base/REVISION"
(cd "$base"; sha256sum --quiet -c SHA256SUMS)
flags=(-Iinclude -I"$base/include" -std=c11 -Wall -Wextra -Werror -pedantic)
gcc "${flags[@]}" -Os -DNATIVE comm.c demo.c -o "$out/demo"
"$out/demo" < actions.txt >"$out/native.csv"
/opt/emsdk/upstream/bin/clang "${flags[@]}" -Oz --target=wasm32 -fno-builtin -nostdlib comm.c demo.c -Wl,--no-entry,--export=field,--export=step,--strip-all -o "$out/comm.wasm"
python3 - "$out/comm.wasm" <<'PY'
from pathlib import Path
import base64,sys
Path('trace.html').write_text(Path('page.in').read_text().replace('WASM_BYTES',base64.b64encode(Path(sys.argv[1]).read_bytes()).decode()))
PY
