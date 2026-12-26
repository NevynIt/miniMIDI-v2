#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
sdk=${SDK:-/mnt/data/android-sdk}
ndk=${NDK:-$sdk/android-ndk-r27d}
case "$1" in
arm64-v8a) triple=aarch64;;
x86_64) triple=x86_64;;
*) exit 1;;
esac
cxx=$ndk/toolchains/llvm/prebuilt/linux-x86_64/bin/$triple-linux-android26-clang++
dir=out/lib/$1
mkdir -p "$dir"
r=out/runtime
flags=(-std=c++20 -O3 -fno-exceptions -fno-rtti -fPIC -fvisibility=hidden -ffunction-sections -fdata-sections -I$r -I$r/vendor/r160 -I$r/vendor/r161 -Ideps -Ideps/reference -Ideps/mmedia/r134 -Ideps/dsp-vm -DR134_SMALL)
if [ "${2:-}" != relink ]; then
 "$cxx" "${flags[@]}" -r -nostdlib -Wl,-r "$r"/*.cpp "$r"/vendor/r159/engine.cpp "$r"/vendor/r160/src/*.cpp out/replay.cpp -o out/$1.o
fi
"$cxx" "${flags[@]}" -static-libstdc++ -shared -Wl,--gc-sections,-z,defs,-z,max-page-size=16384,-soname,libcrossing.so -s out/$1.o src/*.cpp -o "$dir/libcrossing.so"
