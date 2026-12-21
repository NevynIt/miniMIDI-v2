#!/usr/bin/env bash
# Offline only. No target access, audio device, network fetch or peer checkout.
set -euo pipefail
ulimit -c 0
cd "$(dirname "$0")/.."
lab=$PWD
src=$lab/r113
pin=64061fdd9210dfe88fb06931cbe32bf4b68a3c8a
mkdir -p build/r113
out=$(mktemp -d "$lab/build/r113/check.XXXXXX")
echo "R113 · build and simulated frames in $out"
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
export PROBE_CACHE=${PROBE_CACHE:-$lab/build}
git -C "$(git rev-parse --show-toplevel)" archive "$pin" labs/apc-emulator labs/patchbay \
    labs/usb-descriptors labs/sequencer labs/lua-runtime/vendor/lua-5.4.8.tar.gz | tar -xf - -C "$out"

g++ -std=c++17 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -no-pie \
    -fno-sanitize-recover=all "$src/test.cpp" -o "$out/model"
"$out/model" | tee "$out/model.log"

cd "$out/labs/apc-emulator"
cp "$src"/{oled,player_view}.hpp r105/
patch -s -p1 < "$src/r105.patch"
bash r101/build.sh prepare
flags=(-std=c++20 -Ibuild/r101 -Ir105 -I../patchbay/include -I../sequencer/include
       -DAPC_LIVE_SAMPLES=1 -DAPC_R105=1 -DPATCHBAY_FIXED16=1
       -Wall -Wextra -Werror -fno-exceptions -fno-rtti)
stock=(../patchbay/src/engine.cpp ../sequencer/src/{editor,player,transport,record}.cpp)
g++ "${flags[@]}" -O3 "$src/replay.cpp" "${stock[@]}" -o "$out/replay"
"$out/replay" "$out" | tee "$out/player.log"
python3 "$src/frames.py" "$out"
if [[ ${1:-} == native ]]; then exit 0; fi

# The default-off path must reproduce the pinned player byte for byte.
bash r101/build.sh > "$out/r101.log" 2>&1 || { tail -25 "$out/r101.log"; exit 1; }
bash r105/build.sh fast
python3 r101/check.py r105
cmake -S r105 -B build/r113 -G Ninja -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD=weact_r80 \
    -DAPC_OLED=ON -DFETCHCONTENT_FULLY_DISCONNECTED=ON \
    -DPICO_TINYUSB_PATH="$PWD/build/live/tinyusb-next" > "$out/link.log" 2>&1
cmake --build build/r113 -j5 >> "$out/link.log" 2>&1 || { tail -25 "$out/link.log"; exit 1; }
python3 - <<'PY'
from pathlib import Path
import hashlib, re, subprocess

def check(folder, enabled):
    base = Path("build", folder, "apc_live")
    elf = base.with_suffix(".elf")
    symbols = subprocess.check_output(["arm-none-eabi-nm", "-C", elf], text=True)
    data = base.with_suffix(".bin").read_bytes()
    assert ("r113::" in symbols) == enabled
    assert (b"PRESS PLAY TO RESUME" in data) == enabled
    for name in ("pio_usb", "tuh_", "spi_init", "r97_mono_program", "r97::WeAct",
                 "i2c_write_blocking", "ws2812", "i2c_write_timeout_us"):
        assert name not in symbols, name
    for marker in (b"PANIC", b"BOOTSEL", b"APC Live R105", b"HALO ON"):
        assert marker in data
    ninja = (base.parent / "build.ninja").read_text()
    assert "-DR101_SPEAKER=0" in ninja and "-DR101_HOST=0" in ninja
    def address(name):
        return int(re.search("^([0-9a-f]+) . " + name + "$", symbols, re.M)[1], 16)
    end = address("__bss_end__")
    gap = address("__HeapLimit") - end
    assert gap > 65536
    sizes = len(data), end - 0x20000000, gap
    print(folder, "BIN / static SRAM / gap", *sizes, "UF2 SHA256",
          hashlib.sha256(base.with_suffix(".uf2").read_bytes()).hexdigest())
    return sizes

before = check("r105/ram", False)
after = check("r113", True)
print("OLED changes in bytes", *(a-b for a,b in zip(after,before)))
PY
