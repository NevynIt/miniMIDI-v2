#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
: "${WORK:?Set WORK to an absolute scratch directory}"
src=${PARITY:-/mnt/data/miniMIDI-parity}
mkdir -p "$WORK"
mkdir "$WORK/inputs"
if [[ -f dependencies.tar.gz ]]; then
  tar xzf dependencies.tar.gz -C "$WORK/inputs"
else
  cp -r "$src"/R16{2,3,4} "$WORK/inputs/"
fi
cd "$WORK/inputs"
sha256sum -c <<'END'
631c313986091594e2d2d50d5004ec90b7a9e59dae1ad60c26b3a38522d434f5  R162/SHA256SUMS
bc7ce0bae0bcdc9ab75791111f32aa401dad8174f015039a2b7d3a0fdbd9766a  R163/SHA256SUMS
ea9b62179247ecc3b5c0f1a6786a2fa80ce1657774e298c2ffb0a58ce1ba4b78  R164/SHA256SUMS
END
for p in R16{2,3,4}; do (cd "$p"; sha256sum --quiet -c SHA256SUMS); done
bash R163/prepare.sh
# Override the example's stack allowance only in the adapter glue.
sed 's/PICO_STACK_SIZE=0x1000 PICO_CORE1_STACK_SIZE=0x1000/PICO_STACK_SIZE=32768 PICO_CORE1_STACK_SIZE=0/' R163/adapter.cmake > R163/pizero.cmake
# The earlier IO archive predates R164's silent callback and blocks().
# Use exactly one graph ABI in all translation units. Keep the USB helper.
for h in graph maps adapters project; do
  mv "R163/build/inputs/$h.hpp" "R163/build/inputs/$h.hpp.orig"
done
# Private, read-only FatFs build from the installed SDK.
mkdir fat
cp "${PICO_SDK_PATH:-/opt/pico-sdk}"/lib/tinyusb/lib/fatfs/source/{ff.c,ff.h,ffconf.h,diskio.h} fat/
sed -i -E 's/^(#define FF_FS_READONLY)[[:space:]]+0/\1 1/;s/^(#define FF_(USE_LFN|FS_RPATH))[[:space:]]+[0-9]+/\1 0/' fat/ffconf.h
z=${CROSSING:-/mnt/data/Crossing-1.5}
mv R164/runtime R164/old
cp -r "$z/R178/runtime" R164/
cp "$z"/R178/{actions.inc,pack/Crossing.mmp} R164/reference/
cp "$z"/R179/medium.hpp R164/reference/
