#!/usr/bin/env bash
# No UF2 generation for the comparison builds. No device I/O.
set -euo pipefail
cd "$(dirname "$0")"
b=$(realpath "$1")
stop=/tmp/minimidi-watch-20261219/STOP
test ! -e "$stop" && test ! -L "$stop"
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
export SOURCE_DATE_EPOCH=1797811200
a="$b/source/labs/apc-emulator"
python3 link.py "$b"
for mode in host halo full; do
    test ! -e "$stop" && test ! -L "$stop"
    bank=ON; small=OFF
    if [[ $mode == host ]]; then bank=OFF; fi
    if [[ $mode == halo ]]; then small=ON; fi
    (cmake -S "$a/usb-study" -B "$b/$mode-link" -G Ninja -DCMAKE_BUILD_TYPE=Release \
     -DPICO_BOARD=weact_r80 -DFETCHCONTENT_FULLY_DISCONNECTED=ON \
     -DPICO_TINYUSB_PATH="$a/build/live/tinyusb-next" -DPICO_PIO_USB_PATH="$a/build/live/Pico-PIO-USB" \
     -DUSB_BANK=$bank -DONLY_HALO=$small -DLOADER="$PWD" -DSTAGE="$b" &&
     cmake --build "$b/$mode-link" --target apc_live -j5) > "$b/$mode.log" 2>&1 || {
         grep -E 'error:|failed|overflowed|undefined reference|Error' "$b/$mode.log" | tail -10; exit 1; }
done
python3 - "$b" <<'PY'
from pathlib import Path
import subprocess,sys
b=Path(sys.argv[1])
print('ELF       Flash  SRAM static  Gap before heap   Reader')
for name in ['R105','host','halo','full']:
    path=(b/'source/labs/apc-emulator/build/r105/ram' if name=='R105' else b/(name+'-link'))/'apc_live.elf'
    nm=subprocess.check_output(['arm-none-eabi-nm','-CS',path],text=True).splitlines()
    def sym(key):return int(next(l.split()[0] for l in nm if l.endswith(' '+key)),16)
    ram=sym('__bss_end__')
    reader=next((int(l.split()[1],16) for l in nm if l.endswith(' usb_bank::boot')),0)
    assert bool(reader)==(name in ('full','halo'))
    if reader:
        assert not any(l.endswith((' disk_write',' f_write',' tuh_msc_write10')) for l in nm)
        assert any(l.endswith(' tuh_msc_read10') for l in nm)
    print(f"{name:6s} {sym('__flash_binary_end')-sym('__flash_binary_start'):8d} {ram-0x20000000:11d} {sym('__HeapLimit')-ram:16d} {reader:8d}")
PY
