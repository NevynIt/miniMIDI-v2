#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
if [[ -f SHA256SUMS ]]; then sha256sum --quiet -c SHA256SUMS; fi
if [[ -z ${WORK:-} ]]; then
  WORK=$(mktemp -d)
  trap 'rm -rf "$WORK"' EXIT
fi
export WORK
bash build.sh
if [[ -f Crossing-RP2040-PiZero.uf2 ]]; then
  cmp "$WORK/arm/crossing.uf2" Crossing-RP2040-PiZero.uf2
  echo "Packaged and rebuilt UF2 match."
fi
bash test.sh
