#!/usr/bin/env bash
# Offline link comparison only. No installation, no board clients.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
test ! -e "$stop"
out=build-r118/linked
mkdir -p "$out"
git -C ../.. archive 64061fdd9210dfe88fb06931cbe32bf4b68a3c8a:labs \
  apc-emulator/{performance,r66/files.hpp,r68,r101,r105,web/live,web/*.js} \
  patchbay/{include,src/engine.cpp} sequencer/{include,src} \
  usb-descriptors/{pico-drive,src,r80,r50} lua-runtime/vendor/lua-5.4.8.tar.gz |tar -C "$out" -xf -
base="$out/apc-emulator"
(cd "$base"; bash r105/build.sh) > "$out/baseline.log" 2>&1 || { tail -16 "$out/baseline.log"; exit 1; }
elf="$base/build/r105/ram/apc_live.elf"
cp "$elf" "$out/base.elf"
test ! -e "$stop"
git show 8824ebaa0cff82977492cdd221e902de4811f230:labs/patchbay/r117/rack.hpp >"$base/r101/rack.hpp"
cp r118/{console,mailbox}.hpp "$base/r101/"
(cd "$base"; patch --batch -p1 <../../../r118/r105.patch; bash r105/build.sh fast) > "$out/console.log" 2>&1 || { tail -18 "$out/console.log"; exit 1; }
arm-none-eabi-size "$out/base.elf" "$elf" |tee "$out/sizes.txt"
arm-none-eabi-nm -C "$elf" >"$out/symbols.txt"
grep -F r118:: "$out/symbols.txt" |head -12 || true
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
