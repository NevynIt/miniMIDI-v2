#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
source r132/flags.sh
stop_check
export D="$PWD"
(cd build-r132; sha256sum -c ../r132/results/pack.sha256; cd folder; sha256sum --quiet -c ../files.sha256)
mkdir -p build-r133
git -C ../.. archive e8289ff0df80 labs/usb-descriptors/{r96,r102,r112} | tar xf - -C build-r133
cd build-r133/labs/usb-descriptors
mkdir -p build/{r102,r112/vendor}
git show fc39c392808d:labs/probe-hub/r131/handoff.json > build/r102/rig.json
tgz=399479837efcc835a807a9d25c0e86a5b93ef5b8.tgz
src=/workspace/labs/usb-descriptors/labs/usb-descriptors/build/r112/vendor/$tgz
if test -f "$src"; then cp "$src" build/r112/vendor/; fi
sed -i 's|^mode=|python3 -B "$D/r133/adapt.py" "$b"\nmode=|' r112/build.sh
bash r112/build.sh on
cp build/r112/on/alpha/alpha.uf2 "$D/build-r133/"
