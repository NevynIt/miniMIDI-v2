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
(cd "$base"; patch --batch --fuzz=0 -p1 <../../../r107/r105.patch && bash r105/build.sh fast) > "$out/afterglow.log" 2>&1 || { tail -18 "$out/afterglow.log"; exit 1; }
arm-none-eabi-size "$out/base.elf" "$elf" |tee "$out/sizes.txt"
arm-none-eabi-nm -C "$elf" >"$out/symbols.txt"
grep -F "r107::hits" "$out/symbols.txt"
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
if [[ ${1:-} == --console ]]; then
  # The R118 revision counter must see selection before its early return.
  # Restore only this generated player's header, then apply M1 first.
  test ! -e "$stop"
  m1=1fb5464c109cd5a31fc2aac4f973ac61b0d1917e
  git -C ../.. archive "$m1:labs/lua-runtime/r118" r105.patch console.hpp mailbox.hpp |tar -C "$base/r101" -xf -
  git show 64061fdd9210dfe88fb06931cbe32bf4b68a3c8a:labs/apc-emulator/r101/player.hpp >"$base/r101/player.hpp"
  git show 8824ebaa0cff82977492cdd221e902de4811f230:labs/patchbay/r117/rack.hpp >"$base/r101/rack.hpp"
  (cd "$base"; patch --batch --fuzz=0 -p1 <r101/r105.patch &&
    patch --batch --fuzz=0 -p1 <../../../r107/r105.patch && bash r105/build.sh fast) > "$out/console.log" 2>&1 || { tail -18 "$out/console.log"; exit 1; }
  arm-none-eabi-size "$out/base.elf" "$elf" |tee "$out/console.txt"
  arm-none-eabi-nm -C "$elf" >"$out/console-symbols.txt"
  grep -F 'r107::hits' "$out/console-symbols.txt"
  grep -Fm2 'r118::' "$out/console-symbols.txt"
  if grep -E ' lua(L)?_|r97::WeAct|tuh_midi| show_audio' "$out/console-symbols.txt"; then exit 1; fi
  test ! -e "$stop"
  R107_TREE="$out" source r107/flags.sh
  g++ "${flags[@]}" -O2 r107/pending.cpp "${engine[@]}" -o "$out/pending"
  git show "$m1:labs/lua-runtime/r118/results/transcript.txt" |sed -n 's/^> \(M1[PDC].*\)$/\1/p' >"$out/fixture.txt"
  "$out/pending" <"$out/fixture.txt" |tee -a "$out/console.txt"
fi
