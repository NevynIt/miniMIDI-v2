#!/usr/bin/env bash
# Run board.sh first with the same destination.
set -euo pipefail
cd "$(dirname "$0")/.."
out=$(realpath "$1")
export PICO_SDK_PATH="${PICO_SDK_PATH:-/opt/pico-sdk}"
git -C ../.. archive 7abeff13487f labs/probe-hub/bringup/r9_weact.h | tar -xf - -C "$out"
mkdir -p "$out/readonly"
cp "$out"/{ff.h,ff.c,ffconf.h,diskio.h,ffunicode.c} "$out/readonly"
sed -i -E 's/^(#define FF_FS_READONLY).*/\1 1/' "$out/readonly/ffconf.h"
for target in pico r9_weact; do
  [[ ! -e /tmp/minimidi-watch-20261219/STOP ]] || exit 97
  build="$out/$target"
  cmake -S r142 -B "$build" -G Ninja -DINPUT="$out" -DPICO_BOARD="$target" \
      -DCMAKE_BUILD_TYPE=MinSizeRel -DFETCHCONTENT_FULLY_DISCONNECTED=ON > "$build.configure" 2>&1
  cmake --build "$build" --parallel 5 >"$build.log" 2>&1 || { tail -15 "$build.log"; exit 1; }
  echo "$target"
  (cd "$build";arm-none-eabi-size player.elf writer.elf enabled.elf selected.elf)
done
python3 - "$out" <<'PY'
import os,subprocess,sys
for target in ["pico","r9_weact"]:
    for variant in ["player","writer","enabled","selected"]:
        elf=os.path.join(sys.argv[1],target,variant+".elf")
        lines=subprocess.check_output(["arm-none-eabi-nm",elf],text=True).splitlines()
        syms={a[2]:int(a[0],16) for a in map(str.split,lines) if len(a)==3}
        flash=syms["__flash_binary_end"]-syms["__flash_binary_start"]
        ram=syms["__bss_end__"]-0x20000000
        print(target,variant,"flash",flash,"static",ram)
PY
python3 r142/stack.py "$out"
