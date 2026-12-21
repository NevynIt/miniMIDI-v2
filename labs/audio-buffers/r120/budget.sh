#!/usr/bin/env bash
# Extract a pinned player into scratch. Build one link-only ELF, never a UF2.
set -euo pipefail
cd "$(dirname "$0")/.."
[[ ! -e /tmp/minimidi-watch-20261219/STOP ]] || exit 1
export R120_SOURCE="$PWD/r120" R120_PINS="$PWD/build/r120/arm/pins"
test -s "$R120_PINS/bus.hpp" || bash r120/arm.sh
rev=f451881676b56afc607abbeb9b3add08bd9cf53b
dest="$PWD/build/r120/link-study"
mkdir -p "$dest"
git -C ../.. archive "$rev" \
  labs/apc-emulator/{performance,web/live,web/preview.js,web/apc-key-25.js,r66/files.hpp,r68/drums.hpp,r101} \
  labs/{patchbay,sequencer}/{src,include} labs/usb-descriptors/{pico-drive,r50/tusb_config.h,r80/weact_r80.h,src} \
  labs/lua-runtime/vendor/lua-5.4.8.tar.gz | tar -xf - -C "$dest"
cd "$dest/labs/apc-emulator"
sed -i '/^pico_add_extra_outputs(apc_live)/d' performance/CMakeLists.txt
cat >> performance/CMakeLists.txt <<'CMAKE'

set(r120 "$ENV{R120_SOURCE}")
target_sources(apc_live PRIVATE "${r120}/budget.cpp")
target_include_directories(apc_live PRIVATE "$ENV{R120_PINS}")
target_link_libraries(apc_live PRIVATE hardware_i2c)
target_link_options(apc_live PRIVATE -Wl,--undefined=r120_budget)
pico_generate_pio_header(apc_live "${r120}/r9.pio")
CMAKE
sed -i '/sha256sum.*apc_live.uf2/d; /^build_profile safe/,$d' r101/build.sh
printf '\nbuild_profile link-only ON ON\n' >> r101/build.sh
bash r101/build.sh
elf=build/r101/link-only/apc_live.elf
test ! -e "${elf%.elf}.uf2"
arm-none-eabi-nm -SC "$elf" | grep -E 'r120_budget$|\(anonymous namespace\)::(transport|panel|r120Ingress|r120Egress|haloLoad)$| __end__$| __StackLimit$'
