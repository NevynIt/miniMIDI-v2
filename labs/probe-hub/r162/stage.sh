#!/bin/bash
# Export one clean, self-contained source + executable handoff from a local commit.
set -euo pipefail
cd "$(dirname "$0")"
base=${PARITY:-/mnt/data/miniMIDI-parity}
dir=${1:-"$base/R162"}
mkdir "$dir"
dir=$(realpath "$dir")
git archive HEAD -- . | tar -xf - -C "$dir"
git show HEAD:LICENSE > "$dir/LICENSE"
echo "labs/probe-hub $(git rev-parse HEAD)" > "$dir/REVISION"
(
    cd "$base"
    sha256sum --quiet -c - <<'HASH'
debcad30f3e6d3b629ad1dcd4cf56abc32d3023875a1e3dc1cdfef412bed78d6  R158/SHA256SUMS
61ccbb165c6c7e0d748b15ee78f06d7b9a0bbd2579b4b4d380f6665fe60dce49  R159/SHA256SUMS
1b24d4fe8e278d2a2a1db1c643de8e4496a03836266505d66540b939043f7815  R160/SHA256SUMS
HASH
    for r in R158 R159 R160; do
        (cd "$r" && sha256sum --quiet -c SHA256SUMS)
        mkdir -p "$dir/inputs/$r"
        cp "$r/REVISION" "$dir/inputs/$r"
    done
    cp R158/{graph.hpp,maps.hpp,rack_adapter.hpp,LICENSE} "$dir/inputs/R158/"
    for r in R159 R160; do cp -R "$r/runtime" "$dir/inputs/$r/"; done
)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$dir"
export INPUTS="$dir/inputs" OUT="$tmp"
bash verify.sh
SAN=1 OUT="$tmp/san" bash verify.sh
bash cross.sh
bash pico.sh >"$tmp/pico.log" 2>&1 || { tail -30 "$tmp/pico.log";exit 1; }
for host in arm aarch64 native; do
    mkdir -p "bin/$host"
    folder="$tmp/$host"
    if [[ $host == native ]];then folder="$tmp";else cp "$folder/libhat162.a" "bin/$host";fi
    cp "$folder"/{drivers,replay,clock} "bin/$host/"
done
mkdir bin/pico
cp "$tmp/pico/libhat162-core.a" bin/pico/
find . -type f ! -name SHA256SUMS -print0 | LC_ALL=C sort -z | xargs -0 sha256sum > SHA256SUMS
sha256sum --quiet -c SHA256SUMS
sha256sum SHA256SUMS
