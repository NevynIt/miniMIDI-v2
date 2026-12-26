#!/bin/bash
set -eu
cd "$(dirname "$0")"
dir=${1:?fresh destination}
pin=/mnt/data/Crossing-1.5/R178
python3 build.py "$dir/room"
cp -R "$pin/android" "$dir/"
cp -R "$pin/runtime" "$pin"/{control.cpp,control.hpp,api.inc,media.hpp,banks.hpp,build.sh,extract.py,replay.cpp,actions.inc,LICENSE} "$dir/"
cp RoomExchange.java verify.sh exchange.sh README.md "$dir/"
git log -1 --format=%H -- web band.mjs duet.cjs build.py model.mjs RoomExchange.java *.sh > "$dir/REVISION"
bash "$dir/verify.sh" exchange
