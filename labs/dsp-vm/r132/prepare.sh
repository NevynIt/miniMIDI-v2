#!/usr/bin/env bash
# Build workspace only. All material comes from completed local Git objects.
set -euo pipefail
cd "$(dirname "$0")/.."
source r132/flags.sh
stop_check
mkdir -p "$out"/{fat,objects}
extract() { git -C ../.. archive "$@" | tar xf - -C "$out"; }
extract 658ba7a061f6121687d2829030ead864e561bd1c labs/object-store/{r65,r91}
extract 98ac4ffc01fe5fe51cb4b1108e8b57b4f4391ea6 labs/mmedia/r90/{manifest.json,state.json}
extract a651c54991da labs/probe-hub/bringup/r9_weact.h
extract 81454abfb2fb labs/dsp-vm/r99/results/score.csv
extract a26b3941703abfce9aa8b159f024fb93729b49cc labs/mmedia/{src,r46,LICENSE,package.json}
if [[ ! -f "$fat/NIGHT 8/manifest.json" ]]; then
    node "$out/labs/mmedia/r46/pack.mjs" build "$fat/NIGHT 8" >/dev/null
fi
python3 "$os/r65/prepare.py" "$fat" "$PICO_SDK_PATH/lib/tinyusb/lib/fatfs/source"
python3 tools/fm_table.py "$out/fm.inc"
stop_check
python3 - <<'PY'
from pathlib import Path
out=Path('build-r132')
restore=(out/'labs/object-store/r91/restore.cpp').read_text()
# Keep the original path builder, exact-size read and RS1 descriptor checks.
(out/'snapshot.inc').write_text('namespace restore {\n'+restore[restore.index('void path('):restore.index('static bool write(')]+'}\nnamespace r65 {\n'+restore[restore.index('bool validExtension('):restore.index('bool bundle(')]+'}\n')
(out/'entries.inc').write_text(''.join(f'GRAPH({i})\n' for i in range(128)))
PY
