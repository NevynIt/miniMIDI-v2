#!/bin/bash
# Export from committed sources to a fresh directory with verified snapshots.
set -euo pipefail
cd "$(dirname "$0")"
dest=${1:?fresh absolute output path}
mkdir "$dest"
git -C ../../.. archive HEAD:labs/mmedia/r179 |tar xf - -C "$dest"
git rev-parse HEAD >"$dest/REVISION"
cp ../LICENSE "$dest/"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
here=$PWD
git -C ../../.. archive 121a2e1a6ea77d1d3e49c4926d4a2a26d7cf8838:labs/android/r170 |tar xf - -C "$work"
cd "$work"
sed "s@root=\$(git rev-parse --show-toplevel)@root=$(git -C "$here" rev-parse --show-toplevel)@" inputs.sh >temp.sh
bash temp.sh
mkdir rp out assets
cp -r "${RP:-/mnt/data/Crossing-1.5/R178}"/{runtime,actions.inc,replay.cpp,control.cpp,pack.cpp} rp/
find rp -type f -print0 |sort -z|xargs -0 sha256sum >"$dest/player.sha256"
tar --sort=name --owner=0 --group=0 --mtime=@0 -czf "$dest/inputs.tar.gz" rp deps content src MobileProbe.java Probe.java inputs.sh inputs.sha256 env.sh balance.py bank.py gm.py mobile.hpp mobile-runtime.py host.sh mobile-test.sh sweep.patch
cp content/GM/*.txt content/LICENSE.txt "$dest/"
python3 bank.py
python3 "$here/pack.py" "$dest/CROSS15.BIN"
cd "$dest"
find . -type f ! -name SHA256SUMS -print0|sort -z|xargs -0 sha256sum >SHA256SUMS
