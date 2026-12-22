#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
d=$PWD/build
if [[ -f dependencies.tar.gz ]]; then mkdir -p "$d"; tar xzf dependencies.tar.gz -C "$d";exit 0;fi
mkdir -p "$d"/{tiny,pio,inputs}
if [[ ! -e $d/tiny/src/tusb.h ]]; then
 git -C /workspace/labs/probe-hub/labs/probe-hub/build/tinyusb-next archive dae3f9a366bfcddbf9dcf1b48d7500286a849539 src LICENSE hw/bsp/rp2040 hw/bsp/family_support.cmake | tar xf - -C "$d/tiny"
 file=/workspace/labs/usb-descriptors/labs/usb-descriptors/build/r112/vendor/399479837efcc835a807a9d25c0e86a5b93ef5b8.tgz
 echo "69564cf94b9b6e4705e9f996a1a9603fa4dbdd36f69ed94a896d0b127eeda14e  $file"|sha256sum -c
 tar xzf "$file" --strip-components=1 -C "$d/pio"
 git -C ../../.. archive e3cd03835a3d5daca817a57dbe626b63e553c542 labs/patchbay/r158/{adapters,graph,maps,project}.hpp | tar xf - --strip-components=3 -C "$d/inputs"
 git -C ../../.. archive e8289ff0df80 labs/usb-descriptors/{usb-host,src,r112/{adapt.py,iso.inc,iso.h,nrzi.h}} | tar xf - --strip-components=2 -C "$d/inputs"
 git show fc39c392808d:labs/probe-hub/bringup/r9_weact.h >"$d/inputs/r9_weact.h"
 python3 "$d/inputs/r112/adapt.py" "$d/pio"
fi
git show e3cd03835a3d:labs/patchbay/r158/usb.hpp >"$d/inputs/usb.hpp"
git show e3ced4dbfe25:labs/stack-boot/r137/card.c | sed '/^bool extra(/,$d' >"$d/inputs/card.c"
git show e3ced4dbfe25:labs/stack-boot/r137/reader.h >"$d/inputs/reader.h"
sed -e 's/spi0/spi1/g' -e 's/CS = 21/CS = 13/g' -e 's/p = 18/p = 10/g' -e 's/p <= 20/p <= 12/g' -e 's/p <= 21/p <= 13/g' -e 's/gpio_pull_up(20)/gpio_pull_up(12)/' "$d/inputs/card.c" >"$d/inputs/external.c"
git show 756919787076:labs/mmedia/r146/link.pio >"$d/inputs/link.pio"
git show a651c54991da:labs/audio-buffers/r120/r9.pio >"$d/inputs/r9.pio"
git show 756919787076:labs/mmedia/r146/bus.cpp | python3 -B peer.py >"$d/inputs/link.inc"
git -C ../../.. archive 1cb16dff6f65 labs/apc-emulator/{r157/{apc,patch}.hpp,performance/{controls,song,kit}.hpp,r66/files.hpp,r135/keys.hpp} | tar xf - --strip-components=2 -C "$d/inputs"
git show 1cb16dff6f65:labs/apc-emulator/pocket/engine/labs/apc-emulator/build/r101/kit_roles.inc >"$d/inputs/kit_roles.inc"
(cd /mnt/data/miniMIDI-parity/R159
 echo '61ccbb165c6c7e0d748b15ee78f06d7b9a0bbd2579b4b4d380f6665fe60dce49  SHA256SUMS'|sha256sum --status -c
 grep ' ./runtime/' SHA256SUMS|sha256sum --status -c
 cp -r runtime "$d/inputs/"
)
