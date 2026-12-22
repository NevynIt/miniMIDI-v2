#!/usr/bin/env bash
# Stage after committing and running check.sh. Refuse to overwrite any handoff.
set -euo pipefail
cd "$(dirname "$0")/.."
dest=${1:-/mnt/data/miniMIDI-parity/R159}
[[ ! -e "$dest" ]] || { echo "Choose a fresh path" >&2; exit 1; }
[[ -z $(git status --porcelain -- r159 include src tools r16) ]]
rev=$(git rev-parse HEAD)
bash r159/export.sh "$dest"
printf 'labs/dsp-vm %s\n' "$rev" > "$dest/REVISION"
(cd "$dest" && find . -type f ! -name SHA256SUMS -print0 | LC_ALL=C sort -z | xargs -0 sha256sum > SHA256SUMS && sha256sum -c SHA256SUMS --quiet)
