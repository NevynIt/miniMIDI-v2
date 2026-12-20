#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
sh geometry.sh
python3 pack.py
cmake -G Ninja -B build/pico -DPICO_BOARD=pico -DCMAKE_BUILD_TYPE=MinSizeRel
cmake --build build/pico -j6
arm-none-eabi-size build/pico/resident.elf build/voice*.elf
python3 - <<'PY'
from pathlib import Path
from hashlib import sha256
b=Path("build")
code=(b/"pico/resident.bin").read_bytes()
assert len(code)<=32768
blob=code.ljust(32768,b'\xff')+(b/'voice1.bin').read_bytes()+b'\xff'*12288
assert len(blob)==49152
(b/'bootstrap.bin').write_bytes(blob)
print(len(code),sha256(blob).hexdigest())
PY
