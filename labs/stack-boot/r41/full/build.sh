#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
bash ../../r40/check.sh
mkdir -p build
sed 's/INCLUDE "pico_flash_region.ld"/FLASH(rx) : ORIGIN = 0x10010000, LENGTH = 16k/' "$PICO_SDK_PATH/src/rp2_common/pico_crt0/rp2040/memmap_default.ld" > build/slot.ld
python3 - <<'PY' > build/increments.h
print('#include <stdint.h>')
print('constexpr uint32_t steps[]={'+','.join(str(round(2**32*440*2**((k-69)/12)/48000)) for k in range(21,109))+'};')
PY
g++ -std=c++17 -O2 -Ibuild bank.cpp -o build/bank
build/bank > build/bank.bin 2>build/expected.h
cmake -G Ninja -B build -DPICO_BOARD=pico -DCMAKE_BUILD_TYPE=MinSizeRel
cmake --build build --target sampler -j6
python3 pack.py
cmake --build build --target loader -j6
arm-none-eabi-size build/{sampler,loader}.elf
python3 - <<'PY'
from pathlib import Path
from hashlib import sha256
b=Path('build')
code=(b/'loader.bin').read_bytes()
assert len(code)<=32768
for role in 'ABC':
    data=code.ljust(32768,b'\xff')+((b/'candidate.bin').read_bytes()[:16384] if role=='A' else
           Path('../../r40/build/voice1.bin').read_bytes()+b'\xff'*12288)
    assert len(data)==49152
    (b/(role+'.bin')).write_bytes(data)
    print(role,sha256(data).hexdigest())
PY
