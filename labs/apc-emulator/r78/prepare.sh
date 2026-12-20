#!/usr/bin/env bash
# Export the four completed lab revisions without touching a sibling checkout.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
running() { [[ ! -e $stop && ! -L $stop ]] || exit 97; }
running
out=$PWD/build/r78
mkdir -p "$out"
extract() { git -C ../.. archive "$@" | tar xm -C "$out"; }
extract cc62abd4e3570e697a7b863bfad7236e15c632cf \
  labs/dsp-vm/{r64,r76,r18/studio.sha256,sampler,studio,examples/duo.rack} \
  labs/usb-descriptors/{studio,ensemble,src}
extract 3027d79abf0322d52e730e8f8c423a10e26e7323 labs/sequencer/{include,src,r04/project.hpp,studio,r47/night.hpp}
extract 45009875cc358e9ed4adf0f758a10638c1e29d49 labs/object-store/r65
d="$out/labs/dsp-vm"
o="$out/labs/object-store/r65"
# R76 prepares R64 and itself extracts and verifies mMedia a26b3941703a.
sed -i "s%git -C ../.. archive%git -C ../../../../../.. archive%" "$d/r76/prepare.sh"
bash "$d/r76/prepare.sh"
running
card="$d/build-r76"
python3 "$o/prepare.py" "$card" "${PICO_SDK_PATH:-/opt/pico-sdk}/lib/tinyusb/lib/fatfs/source"
for f in ff ffunicode; do
  gcc -O2 -fPIC -c "$card/$f.c" -o "$card/$f.o"
done
g++ -std=c++17 -O2 -fPIC -shared -DR65_SEED -I"$card" "$o"/{store,sandbox}.cpp \
  "$card"/{ff,ffunicode}.o -o "$card/test.so"
python3 "$o/rehearse.py" "$card" seed
running
patch --batch -d "$o" -p0 < r78/settings.patch
python3 r78/assets.py "$card"
touch "$out/prepared"
