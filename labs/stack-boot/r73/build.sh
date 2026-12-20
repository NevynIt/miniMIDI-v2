#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
bash ../r41/full/check.sh
cmake -G Ninja -B build -DPICO_BOARD=pico -DCMAKE_BUILD_TYPE=MinSizeRel
cmake --build build --target loader -j6
arm-none-eabi-size build/loader.elf
python3 - <<'PY'
from pathlib import Path
from hashlib import sha256
code=Path('build/loader.bin').read_bytes()
assert len(code)<=32768
data=code.ljust(32768,b'\xff')+Path('../r40/build/voice1.bin').read_bytes()+b'\xff'*12288
assert len(data)==49152
Path('build/base.bin').write_bytes(data)
print(sha256(data).hexdigest())
PY
