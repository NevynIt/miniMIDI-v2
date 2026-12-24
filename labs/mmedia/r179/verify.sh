#!/bin/bash
set -euo pipefail
ulimit -c 0
cd "$(dirname "$0")"
here=$PWD
if [[ -f SHA256SUMS ]];then sha256sum --quiet -c SHA256SUMS;fi
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cd "$work"
if [[ -f "$here/inputs.tar.gz" ]];then
 tar xf "$here/inputs.tar.gz"
 sha256sum --quiet -c "$here/player.sha256"
else
 git -C "$here" archive 121a2e1a6ea77d1d3e49c4926d4a2a26d7cf8838:labs/android/r170 |tar xf -
 sed "s@root=\$(git rev-parse --show-toplevel)@root=$(git -C "$here" rev-parse --show-toplevel)@" inputs.sh >temp.sh
 bash temp.sh
 mkdir rp
 cp -r "${RP:-/mnt/data/Crossing-1.5/R178}"/{runtime,actions.inc,replay.cpp,control.cpp,pack.cpp} rp/
fi
source env.sh
bash host.sh
bash mobile-test.sh
python3 "$here/pack.py" "$work/CROSS15.BIN"
if [[ -e "$here/CROSS15.BIN" ]];then cmp CROSS15.BIN "$here/CROSS15.BIN";fi
sha256sum CROSS15.BIN assets/Pocket.pcm content/GM/TimGM6mb.sf2
bash "$here/run.sh" "$work/CROSS15.BIN"
sha256sum out/host/{events.bin,take.pcm,After.mmp,bank-*,Return.mmp,Chain*.mmp}
