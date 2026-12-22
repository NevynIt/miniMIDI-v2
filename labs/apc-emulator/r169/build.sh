#!/bin/bash
set -euo pipefail
ulimit -c 0
src=$(cd "$(dirname "$0")" && pwd)
inputs=${PARITY:-/mnt/data/miniMIDI-parity}
if [[ -z ${PARITY:-} && -d $src/inputs ]]; then inputs=$src/inputs; fi
base=$inputs/R164
hat=$inputs/R162
(cd "$inputs"; sha256sum -c "$src/pins.sha256")
for tree in "$base" "$hat"; do
    (cd "$tree"; sha256sum --quiet -c SHA256SUMS)
done
mkdir -p "$src/build"
for arch in armhf arm64; do (
    source "$src/env.sh"
    out="$src/build/$arch"
    mkdir -p "$out/build"
    cd "$out"
    cp -R "$base"/{reference,results,wasm.cjs} .
    cp "$base/bin/check.wasm" build/
    cd build
    "$target-g++-12" --version | head -1
    "${qemu[0]}" --version | head -1
    "${cc[@]}" -r "$base"/runtime/*.cpp "$base/runtime/vendor/r159/engine.cpp" "$base"/runtime/vendor/r160/src/*.cpp -o player.o
    "${cc[@]}" -DHOST ../reference/replay.cpp player.o -o replay
    "${cc[@]}" "$src/engine.cpp" player.o -o crossing
    "$target-size" crossing player.o
    "$target-readelf" -h crossing | grep -E 'Machine:|Flags:'
    "$target-readelf" -A crossing | grep -E 'Tag_CPU_arch:|Tag_FP_arch:|Tag_ABI_VFP_args:' || true
    "$target-readelf" -d crossing | grep NEEDED
    sha256sum crossing
    "${qemu[@]}" ./replay ../reference/Crossing.mmp 48
    cd ..
    sha256sum -c results/baseline.sha256
    node wasm.cjs
    cmp reference/Return.mmp build/Return.mmp
    cd build
    python3 -B "$src/replay.py" "${qemu[@]}" ./crossing
    python3 -B "$src/session_test.py" "${qemu[@]}" ./crossing
    "${cc[@]}" -std=c++17 -Wno-error -DHAT_MOCK_CALLS -I"$hat/test" "$hat/drivers.cpp" -Wl,--wrap={open,close,ioctl,write,flock} -o drivers
    if "$target-nm" -u drivers | grep -E ' (open|open64|ioctl|write|flock)@'; then exit 1; fi
    "${qemu[@]}" ./drivers
    source "$src/package.sh"
) | tee "$src/build/$arch.log"; done
for mode in change verify; do
    for arch in armhf arm64; do (
        source "$src/env.sh"
        other=armhf
        if [[ $arch == armhf ]]; then other=arm64; fi
        cd "$src/build/$arch/build"
        if [[ $mode == change ]]; then
            python3 -B "$src/exchange.py" change "../../$other/build/LinuxAfter.mmp" "${qemu[@]}" ./crossing
        else
            python3 -B "$src/exchange.py" verify "../../$other/build/LinuxReturn.mmp" "${qemu[@]}" ./crossing
            "${qemu[@]}" ./replay "../../$other/build/Return.mmp"
        fi
    ) | tee -a "$src/build/$arch.log"; done
done
cd "$src/build"
cmp armhf/build/take.pcm arm64/build/take.pcm
cmp armhf/build/events.bin arm64/build/events.bin
sha256sum crossing-*.tar.gz | tee packages.sha256
