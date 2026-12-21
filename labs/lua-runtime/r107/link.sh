#!/usr/bin/env bash
# Offline R105 link comparison only. No installation, no board clients.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
test ! -e "$stop"
out=build-r107/linked
bash r107/export.sh
bash r107/inputs.sh --link
base="$out/apc-emulator"
(cd "$base"; bash r105/build.sh) > "$out/baseline.log" 2>&1 || { tail -16 "$out/baseline.log"; exit 1; }
elf="$base/build/r105/ram/apc_live.elf"
cp "$elf" "$out/base.elf"
test ! -e "$stop"
cp r107/afterglow.hpp "$base/r101/"
(cd "$base"; patch --batch -p1 <../../../r107/r105.patch; bash r105/build.sh fast) > "$out/afterglow.log" 2>&1 || { tail -18 "$out/afterglow.log"; exit 1; }
arm-none-eabi-size "$out/base.elf" "$elf" |tee "$out/sizes.txt"
arm-none-eabi-nm -C "$elf" >"$out/symbols.txt"
grep -F r107:: "$out/symbols.txt" |head -12 || true
if grep -E ' lua(L)?_|r97::WeAct|tuh_midi| show_audio' "$out/symbols.txt"; then exit 1; fi
python3 - "$out/base.elf" "$elf" <<'PY' |tee -a "$out/sizes.txt"
import subprocess,sys
def read(file):
    names={}
    for row in subprocess.check_output(["arm-none-eabi-nm",file],text=True).splitlines():
        p=row.split()
        if len(p)==3: names[p[2]]=int(p[0],16)
    return names
before,after=map(read,sys.argv[1:])
for symbol in ["__flash_binary_end","__bss_end__"]:
    print(symbol,hex(before[symbol]),"to",hex(after[symbol]),"delta",after[symbol]-before[symbol],"bytes")
print("Linked SRAM from BSS end to heap limit",after["__HeapLimit"]-after["__bss_end__"],"bytes")
PY
