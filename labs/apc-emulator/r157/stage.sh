#!/usr/bin/env bash
# Stage to a fresh directory. Include only public sources and generated demos.
set -euo pipefail
cd "$(dirname "$0")/.."
dest=${1:-/mnt/data/miniMIDI-parity/R157}
mkdir "$dest"
dest=$(cd "$dest" && pwd)
cp ../../LICENSE GRIDPICO-LICENSE PROTOCOL.md "$dest"
cp -R r157 "$dest/"
cp --parents performance/{controls,kit,music,panel,song}.hpp r66/files.hpp r68/drums.hpp r135/keys.hpp "$dest"
cp --parents -r pocket/engine/labs/{patchbay,sequencer} "$dest"
cp --parents pocket/engine/labs/apc-emulator/{performance/{panel,kit,music}.hpp,r66/files.hpp,r68/drums.hpp,build/r101/kit_roles.inc} "$dest"
cp --parents web/{example.css,preview.js,apc-key-25.js,surfaces/pages.js} "$dest"
cp -R web/{shared,live,p85-wrap,pocket,r101,r135} "$dest/web"
mkdir -p "$dest/inputs/r158" "$dest/bin"
cp build/r157/graph/*.hpp ../../LICENSE "$dest/inputs/r158"
cp -R /mnt/data/miniMIDI-parity/R159/runtime "$dest/inputs/r159"
cp build/r157/{controls,replay,graph-test,controls.cjs,replay.cjs,cortex-m*.o} "$dest/bin"
cp r157/README.md "$dest/README.md"
git rev-parse HEAD > "$dest/REVISION"
(
  cd "$dest"
  find . -type f ! -name SHA256SUMS -print0 | LC_ALL=C sort -z | xargs -0 sha256sum > SHA256SUMS
  sha256sum --quiet -c SHA256SUMS
  sha256sum SHA256SUMS
)
