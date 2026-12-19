#!/usr/bin/env bash
# Build only. No USB access or changes to the SDK checkout.
set -euo pipefail
cd "$(dirname "$0")/.."
sdk=${PICO_SDK_PATH:?set PICO_SDK_PATH}
test "$(git -c safe.directory='*' -C "$sdk" rev-parse HEAD)" = bddd20f928ce76142793bef434d4f75f4af6e433
case ${1:-} in
    dual|native|workbench) mode="$1" ;;
    *) echo "Use dual, native or workbench" >&2; exit 2 ;;
esac
function pinned_dependency() {
    local dir=$1 repo=$2 tag=$3 rev=$4
    if ! test -d "$dir"; then
        git clone --depth 1 --branch "$tag" "https://github.com/$repo.git" "$dir"
    fi
    test "$(git -C "$dir" rev-parse HEAD)" = "$rev"
    git -C "$dir" diff --quiet HEAD --
}
mkdir -p build
pinned_dependency build/tinyusb-next hathach/tinyusb 0.21.0 dae3f9a366bfcddbf9dcf1b48d7500286a849539
rev=${HUB_REV:-$(git rev-parse --short=12 HEAD)}
export SOURCE_DATE_EPOCH=${SOURCE_DATE_EPOCH:-$(git show -s --format=%ct "$rev")}
dir=build/$mode
case $mode in
    dual)
        pinned_dependency build/Pico-PIO-USB sekigon-gonnoc/Pico-PIO-USB 0.7.3 b186e36bea0f3bcc2ee94ca1fa81e7f71281443a
        args=(-DBENCH_DUAL=1 -DPICO_PIO_USB_PATH="$PWD/build/Pico-PIO-USB") ;;
    native) args=(-DBENCH_HOST=1) ;;
    workbench) args=(-DWORKBENCH=1 -DHUB_REV="$rev") ;;
esac
cmake -G Ninja -B "$dir" -S experiments -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD=pico \
    -DPICO_TINYUSB_PATH="$PWD/build/tinyusb-next" "${args[@]}"
cmake --build "$dir" -j8
if [[ $mode == workbench ]]; then
    arm-none-eabi-size "$dir"/hub_program.elf
    for ext in uf2 elf; do
        install -m 644 "$dir/hub_program.$ext" "artifacts/probe-hub-workbench.$ext"
    done
    sha256sum artifacts/probe-hub-workbench.uf2 | cut -d" " -f1 >artifacts/probe-hub-workbench.uf2.sha256
else
    arm-none-eabi-size "$dir/learn.elf"
    sha256sum "$dir/learn.uf2"
fi
