#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
[[ ! -e /tmp/minimidi-watch-20261219/STOP && ! -L /tmp/minimidi-watch-20261219/STOP ]]
out=$PWD/build-r128
mkdir -p "$out"
extract(){ git -C ../.. archive "$@" | tar xf - -C "$out"; }
extract 3e51dc1857a76ee8c4a7ca0192a71ab9c0dfe433 labs/{apc-emulator/{performance,web/live,r66/files.hpp,r68/drums.hpp,r101},lua-runtime/vendor/lua-5.4.8.tar.gz,patchbay/{include,src},sequencer/{include,src}}
extract afd6c86643137193e262bf1ee7957ff1668a95de labs/mmedia/r98/{mmb1.hpp,stage,flash}
extract 81454abfb2fb455463564aca1fdb264067389f1a labs/dsp-vm/r99/results/{score.csv,render.csv}
extract 637adb1599ea labs/stack-boot/{r126/gaps.hpp,r104/halo.hpp}
extract d51f31f6a659 labs/sequencer/r125/fixtures/hesitation.csv
cd "$out/labs/apc-emulator"
bash r101/build.sh prepare
cmp r101/r99/BANK.BIN ../mmedia/r98/flash/BANK.BIN
python3 - <<'PY'
from pathlib import Path
import csv
played=csv.DictReader(open('../sequencer/r125/fixtures/hesitation.csv'))
vel=[int(e['data2']) for e in played if e['status']=='144' and e['cable']=='0'][:4]
assert vel==[32,64,96,127]
rows=csv.DictReader(open('../dsp-vm/r99/results/score.csv'))
Path('build/r101/phrase.inc').write_text(''.join('{'+','.join(r.values())+'},\n' for r in rows))
src=Path('../mmedia/r98/stage/BANK.BIN').read_bytes()
Path('build/r101/long_bank.hpp').write_text('namespace mmb1 { inline constexpr uint8_t longBank[] = {\n'+'\n'.join(','.join(map(str,src[i:i+32]))+',' for i in range(0,len(src),32))+'\n}; }\n')
PY
if [[ ${1:-} != bare ]]; then
    patch --silent -p1 <"$out/../r128/live.patch"
    cp "$out/../r128/colour.hpp" performance/
fi
