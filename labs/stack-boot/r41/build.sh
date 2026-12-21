#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
bash ../r40/check.sh
cmake -G Ninja -B build -DPICO_BOARD=pico -DCMAKE_BUILD_TYPE=MinSizeRel
cmake --build build -j6
arm-none-eabi-size build/resident.elf
python3 -B - <<'PY'
import sys
from pathlib import Path
from hashlib import sha256
sys.path.insert(0,'../r40')
from protocol import IMAGE
code=Path('build/resident.bin').read_bytes()
assert len(code)<=32768
original=Path('../r40/build/bootstrap.bin').read_bytes()
for role in 'ABC':
    data=code.ljust(32768,b'\xff')+original[32768:45056]+(IMAGE if role=='A' else b'\xff'*4096)
    assert len(data)==49152 and (IMAGE in data)==(role=='A')
    Path('build/'+role+'.bin').write_bytes(data)
    print(role,sha256(data).hexdigest())
PY
