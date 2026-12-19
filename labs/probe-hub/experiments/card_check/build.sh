#!/usr/bin/env bash
# No deployment. SDK sources and their license stay intact.
set -euo pipefail
cd "$(dirname "$0")/../.."
d=build/card-check
s=experiments/card_check
test "$(git -c safe.directory='*' -C "${PICO_SDK_PATH:?}" rev-parse HEAD)" = bddd20f928ce76142793bef434d4f75f4af6e433
stamp=$(sha256sum "$s"/{build.sh,CMakeLists.txt,files.hpp,main.cpp} experiments/{card_bus.hpp,r01/wave.hpp} src/yd_bench.hpp | sha256sum | cut -c1-12)
fat=$PICO_SDK_PATH/lib/tinyusb/lib/fatfs/source
for target in native pico; do
    out=$d/$target
    mkdir -p "$out/fat"
    cp "$fat"/{ff.c,ff.h,ffunicode.c,ffconf.h,diskio.h} "$out/fat/"
    sed -E -i 's/^(#define FF_FS_EXFAT\s+)0/\11/;s/^(#define FF_LFN_UNICODE\s+)0/\12/;s/^(#define FF_LFN_BUF\s+)255/\1768/;s/^(#define FF_VOLUMES\s+)4/\11/;s/^(#define FF_FS_RPATH\s+)2/\10/;s/^(#define FF_FS_NORTC\s+)1/\10/' "$out/fat/ffconf.h"
    if [[ $target == native ]]; then
        sed -E -i 's/^(#define FF_USE_MKFS\s+)0/\11/' "$out/fat/ffconf.h"
        for lib in ff ffunicode; do
            gcc -O2 -c "$out/fat/$lib.c" -o "$out/$lib.o"
        done
        g++ -O2 -I"$out/fat" -std=c++17 -Wall -Wextra -Werror "$s/test.cpp" "$out"/{ff,ffunicode}.o -o "$out/test"
        "$out/test"
    else
        cmake -G Ninja -B "$out" -S "$s" -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD=pico -DCHECK_BUILD="$stamp"
        cmake --build "$out" -j8
        arm-none-eabi-size "$out/card_check.elf"
        sha256sum "$out/card_check.uf2"
        echo "$stamp" >"$out/source.txt"
    fi
done
