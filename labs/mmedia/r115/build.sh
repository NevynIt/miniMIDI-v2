#!/usr/bin/env bash
# Build the pack in a fresh host directory. Keep transient engine sources,
# test screenshots, local filenames and fixtures out of the card folder.
set -euo pipefail
cd "$(dirname "$0")/.."
dest=$(realpath -m "${1:?Usage: bash r115/build.sh NEW_DIRECTORY}")
[[ ! -e "$dest" ]] || { echo "Output already exists" >&2; exit 1; }
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
export PLAYWRIGHT_BROWSERS_PATH=${R115_BROWSERS:-0}
bash r115/engines.sh "$scratch"
node r115/pack.mjs "$scratch" "$dest"
(cd "$dest/miniMIDI/R115-01" && sha256sum --check SHA256.TXT)
node r115/check.mjs "$scratch" "$dest"
