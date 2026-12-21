#!/usr/bin/env bash
# A transparent instruction budget, never a cycle measurement.
set -euo pipefail
cd "$(dirname "$0")/.."
[[ ! -e /tmp/minimidi-watch-20261219/STOP && ! -L /tmp/minimidi-watch-20261219/STOP ]]
arm-none-eabi-g++ -mcpu=cortex-m33 -mthumb -O3 -std=c++17 -fno-exceptions -fno-rtti \
    -Ibuild-r99/bank -c r99/cost.cpp -o build-r99/cost.o
arm-none-eabi-objdump --no-show-raw-insn -d build-r99/cost.o >build-r99/cost.dis
arm-none-eabi-nm -S build-r99/cost.o
python3 - <<'PY'
from pathlib import Path
import re
data = Path('build-r99/cost.dis').read_text()
def count(body):
    return sum(m != 'nop' for m in re.findall(r'^\s*[0-9a-f]+:\s+([a-z][.\w]*)',body,re.M))
attacks, body = data.split('<attacks>:')[1].split('<reed>:')
a, r = count(attacks), count(body)
# This GCC emits four copies of the mix path. Fail if a different toolchain
# emits a loop or calls a separate routine. Inspect cost.dis before updating.
assert a > 160 and r > 10 and not re.search(r'\bblx?\s',data)
print(f'Four attacks {a} instruction sites. One FM body {r}.')
lines=['fmBodies,mixSites,bodySites,frames,assumedCPI,estimatedUs120MHz']
for n in (0,3,16):
    for cpi in [1,2,3]:
        lines.append(f'{n},{a},{r},48,{cpi},{(a+n*r)*48*cpi/120:.1f}')
print(*lines,sep='\n')
Path('build-r99/cost.csv').write_text('\n'.join(lines)+'\n')
PY
