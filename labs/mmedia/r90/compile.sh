#!/usr/bin/env bash
# Build the state module and DSP image in a private, disposable build directory.
set -euo pipefail
cd "$(dirname "$0")/.."
work=${1:?provide scratch directory}
test ! -e /tmp/minimidi-watch-20261219/STOP
test ! -L /tmp/minimidi-watch-20261219/STOP
dsp=../dsp-vm
cmake -S "$dsp" -B "$work/dsp" -G Ninja -DCMAKE_BUILD_TYPE=Release -DFETCHCONTENT_FULLY_DISCONNECTED=ON \
  -DDSP_ARITHMETIC=FIXED -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 >/dev/null
cmake --build "$work/dsp" --target cli --parallel 2
"$work/dsp/cli" assemble "$dsp/studio/ember.dsp" "$work/ember.dvm"
${WASM_CXX:-/opt/emsdk/upstream/bin/clang++} --target=wasm32 -nostdlib -Oz \
  -Wl,--no-entry,--strip-all,--export=revision,--export=value,--export=restore,--export=turn,--export=change \
  r90/controls.cpp -o "$work/controls.wasm"
python3 - "$work" <<'PY'
from base64 import b64encode
from pathlib import Path
import sys
root = Path(sys.argv[1])
with (root/'generated.js').open('w') as f:
    print('// Reproduce with r90/compile.sh from the lab.', file=f)
    for name in ['controls.wasm', 'ember.dvm']:
        raw = (root/name).read_bytes()
        print("export const", name.split('.')[0], "= '" + b64encode(raw).decode() + "';",file=f)
        print(name,len(raw),'bytes')
PY
