#!/usr/bin/env bash
# Two offline R105 links, both already include the R107 second set.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
export R129_TARGET=build-r129/linked
bash r129/inputs.sh
source r129/flags.sh
(cd "$apc"; bash r105/build.sh) > "$b/baseline.log" 2>&1 || { tail -16 "$b/baseline.log"; exit 1; }
elf="$apc/build/r105/ram/apc_live.elf"
cp "$elf" "$b/base.elf"
test ! -e "$stop"
cp r129/{gesture,knobs,learned,travel}.hpp "$apc/r101/"
(cd "$apc"; patch --batch --fuzz=0 -p1 <../../../r129/r107.patch && bash r105/build.sh fast) > "$b/motion.log" 2>&1 || { tail -18 "$b/motion.log"; exit 1; }
arm-none-eabi-size "$b/base.elf" "$elf" |tee "$b/sizes.txt"
arm-none-eabi-nm -C "$elf" >"$b/symbols.txt"
grep -Fm1 'r129::learned' "$b/symbols.txt"
if grep -E ' lua(L)?_|r97::WeAct|tuh_midi| show_audio' "$b/symbols.txt"; then exit 1; fi
python3 - "$b/base.elf" "$elf" <<'PY' |tee -a "$b/sizes.txt"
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
test ! -e "$stop"
g++ "${flags[@]}" -O2 r129/travel_test.cpp "${engine[@]}" -o "$b/travel_test"
"$b/travel_test" |tee -a "$b/sizes.txt"
if [[ ${1:-} == --console ]]; then
  test ! -e "$stop"
  m1=1fb5464c109cd5a31fc2aac4f973ac61b0d1917e
  git -C ../.. archive "$m1:labs/lua-runtime/r118" r105.patch console.hpp mailbox.hpp |tar -C "$apc/r101" -xf -
  git show 64061fdd9210dfe88fb06931cbe32bf4b68a3c8a:labs/apc-emulator/r101/player.hpp >"$apc/r101/player.hpp"
  git show 8824ebaa0cff82977492cdd221e902de4811f230:labs/patchbay/r117/rack.hpp >"$apc/r101/rack.hpp"
  (cd "$apc"; patch --batch --fuzz=0 -p1 <r101/r105.patch &&
    patch --batch --fuzz=0 -p1 <../r107/r105.patch &&
    patch --batch --fuzz=0 -p1 <../../../r129/r107.patch && bash r105/build.sh fast) > "$b/console.log" 2>&1 || { tail -18 "$b/console.log"; exit 1; }
  arm-none-eabi-size "$elf" |tee "$b/console.txt"
  arm-none-eabi-nm -C "$elf" >"$b/console-symbols.txt"
  grep -Fm1 'r129::learned' "$b/console-symbols.txt"
  grep -Fm1 'r118::' "$b/console-symbols.txt"
  if grep -E ' lua(L)?_|r97::WeAct|tuh_midi| show_audio' "$b/console-symbols.txt"; then exit 1; fi
  g++ "${flags[@]}" -O2 r129/travel_test.cpp "${engine[@]}" -o "$b/combined_test"
  "$b/combined_test" |tee -a "$b/console.txt"
fi
