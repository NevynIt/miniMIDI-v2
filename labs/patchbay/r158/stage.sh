#!/usr/bin/env bash
# Stage only the tracked handoff and its pinned generated inputs. Run in this checkout.
set -euo pipefail
cd "$(dirname "$0")"
base=${1:-/mnt/data/miniMIDI-parity/R158}
r159=/mnt/data/miniMIDI-parity/R159
revision=$(git rev-parse HEAD)
(
  cd "$r159"
  echo '61ccbb165c6c7e0d748b15ee78f06d7b9a0bbd2579b4b4d380f6665fe60dce49  SHA256SUMS' | sha256sum -c -
  grep '  ./runtime/' SHA256SUMS | sha256sum -c --quiet -
)
mkdir -p "$(dirname "$base")"
base=$(realpath -m "$base")
if test -e "$base"; then
  echo "Choose a fresh output directory to preserve $base" >&2
  exit 1
fi
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
out="$temp/pin"
mkdir -p "$out/inputs"
git -C ../../.. archive "$revision:labs/patchbay/r158" | tar -xf - -C "$out"
git show "$revision:LICENSE" > "$out/LICENSE"
printf 'labs/patchbay %s\n' "$revision" > "$out/REVISION"
python3 -B "$out/inputs.py" "$temp/derived"
(
 cd "$temp/derived"
 cp --parents tables.cpp compact.inc sine.inc fm.inc dsp-vm/r64/starter.hpp \
  usb-descriptors/usb-host/{audio,inventory,patchbay,router}.hpp \
  usb-descriptors/usb-host/GRIDPICO-LICENSE usb-descriptors/src/full_speed.hpp \
  usb-descriptors/{build/r79/captures.inc,r79/fixtures.hpp,ensemble/dsp-vm/NOTICE.md} "$out/inputs"
 cp -r usb-descriptors/ensemble/dsp-vm/include "$out/inputs/usb-descriptors/ensemble/dsp-vm/"
)
cp -r "$r159/runtime" "$out/inputs/"
cp "$r159/REVISION" "$out/inputs/R159"
cd "$out"
make -s OUT=build verify wasm
cp build/{example,concert,tests,performance,performance.js,performance.wasm} .
rm -r build
find . -type f ! -name SHA256SUMS -print0 | LC_ALL=C sort -z | xargs -0 sha256sum > SHA256SUMS
sha256sum -c --quiet SHA256SUMS
sha256sum SHA256SUMS
mv "$out" "$base"
