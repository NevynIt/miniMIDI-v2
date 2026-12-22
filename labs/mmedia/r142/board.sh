#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
[[ ! -e "$stop" && ! -L "$stop" ]] || exit 97
out=$(realpath -m "$1")
mkdir "$out"
git -C ../.. archive e39b2fb44d33 labs/object-store/r138 | tar -xf - -C "$out"
git -C ../.. archive e0f16135c36b labs/mmedia/r134 labs/dsp-vm/sampler/{crc,player}.hpp | tar -xf - -C "$out"
export PICO_SDK_PATH="${PICO_SDK_PATH:-/opt/pico-sdk}"
base="$out/labs/object-store/r138"
cp "$PICO_SDK_PATH"/lib/tinyusb/lib/fatfs/source/{ff.h,ff.c,ffconf.h,diskio.h,ffunicode.c} "$out"
sed -i -E 's/^(#define FF_LFN_UNICODE).*/\1 2/;s/^(#define FF_LFN_BUF).*/\1 765/;s/^(#define FF_FS_RPATH).*/\1 0/;s/^(#define FF_VOLUMES).*/\1 1/;s/^(#define FF_FS_TINY).*/\1 1/;s/^(#define FF_USE_LABEL).*/\1 1/;s/^(#define FF_NORTC_YEAR).*/\1 2026/;s/^(#define FF_NORTC_MON).*/\1 12/;s/^(#define FF_NORTC_MDAY).*/\1 22/' "$out/ffconf.h"
flags=(-std=c++17 -Wall -Wextra -Werror -I"$base" -I"$out" -I"$out/labs/dsp-vm" -I"$out/labs/mmedia/r134" -DR134_SMALL -DR14 -DR12_PAGES=8)
node r142/taps.mjs >"$out/taps.hpp"
cmp r142/taps.hpp "$out/taps.hpp"
g++ "${flags[@]}" -O2 r142/generate.cpp -o "$out/generate"
mkdir "$out/bank"
(cd "$out/bank"; ../generate > ../crc.txt)
cmp r142/crc.txt "$out/crc.txt"
sha=$(realpath r142/sha256.txt)
(cd "$out/bank"; sha256sum --quiet -c "$sha")
sed -e '/^int main(/,$d' -e 's/^static void trial/[[maybe_unused]] static void trial/' "$base/native.cpp" > "$out/model.hpp"
san=(-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -no-pie)
for f in ff ffunicode; do gcc -std=c11 "${san[@]}" -c "$out/$f.c" -o "$out/$f.o"; done
g++ "${flags[@]}" "${san[@]}" r142/card.cpp "$base/disk.cpp" "$out"/{ff,ffunicode}.o -o "$out/card"
"$out/card"
g++ "${flags[@]}" -UR12_PAGES -DR12_PAGES=64 -O2 r142/vectors.cpp -o "$out/vectors"
(cd "$out/bank"; ../vectors >../vectors.txt)
cmp r142/vectors.txt "$out/vectors.txt"
echo "Matched file checksums and 150 stereo score vectors"
