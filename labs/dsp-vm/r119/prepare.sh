#!/usr/bin/env bash
# Immutable inputs from the shared clone. No sibling checkout reads or hardware.
set -euo pipefail
cd "$(dirname "$0")/.."
[[ ! -e /tmp/minimidi-watch-20261219/STOP && ! -L /tmp/minimidi-watch-20261219/STOP ]]
transport=a651c54991da2cf1c18c10dcb07f8627369f1658
routing=8824ebaa0cff82977492cdd221e902de4811f230
apc=3e51dc1857a76ee8c4a7ca0192a71ab9c0dfe433
out=$PWD/build-r119
mkdir -p "$out"
extract() { git -C ../.. archive "$@" | tar xf - -C "$out"; }
extract "$transport" labs/audio-buffers/r120 labs/probe-hub/bringup/{r9_weact.h,update/application.cmake}
extract "$routing" labs/patchbay/r117/{rack.hpp,mix.hpp,lanes.hpp,worker.hpp}
extract "$apc" labs/{apc-emulator/{performance,web/live,r66/files.hpp,r68/drums.hpp,r101},lua-runtime/vendor/lua-5.4.8.tar.gz,patchbay/{include,src},sequencer/{include,src}}
extract afd6c86643137193e262bf1ee7957ff1668a95de labs/mmedia/r98/{mmb1.hpp,stage,flash}
extract 81454abfb2fb455463564aca1fdb264067389f1a labs/dsp-vm/r99/results/score.csv
cd "$out/labs/apc-emulator"
bash r101/build.sh prepare
cmp r101/r99/BANK.BIN ../mmedia/r98/flash/BANK.BIN
python3 - <<'PY'
import csv
with open('../dsp-vm/r99/results/score.csv') as f,open('build/r101/phrase.inc','w') as out:
    for row in csv.DictReader(f):
        print('    {'+','.join(row.values())+'},',file=out)
PY
python3 - <<'PY'
from pathlib import Path
src=Path('../mmedia/r98/stage/BANK.BIN').read_bytes()
Path('build/r101/long_bank.hpp').write_text('namespace mmb1 { inline constexpr uint8_t longBank[] = {\n'+'\n'.join(','.join(map(str,src[i:i+32]))+',' for i in range(0,len(src),32))+'\n}; }\n')
PY
