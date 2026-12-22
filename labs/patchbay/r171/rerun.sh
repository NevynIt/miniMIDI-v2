#!/bin/bash
# Linux lab environment. Fresh scratch only. No signing, service changes or device APIs.
set -euo pipefail
ulimit -c 0
src=$(cd "$(dirname "$0")" && pwd)
inputs=$(realpath "${1:-/mnt/data/miniMIDI-parity}")
tmp=${2:-$(mktemp -d)}
mkdir -p "$tmp"
cd "$tmp"
tmp=$PWD
test ! -e R164
export PYTHONDONTWRITEBYTECODE=1
export PYTHONPATH=${UNICORN_PATH:-/workspace/labs/probe-hub/labs/probe-hub/build/yd-pre-console/emul}
python3 -c 'import unicorn'
mkdir log
echo "Scratch output $tmp"
(
 cd "$inputs"
 sha256sum -c "$src/pins.sha256"
 for p in R16{4..9} R170;do
   (cd "$p";sha256sum --quiet -c SHA256SUMS)
   cp -a "$p" "$tmp/"
 done
)
run(){
 local log=$1
 shift
 (set -ex; "$@") >"log/$log.txt" 2>&1
 echo "$log passed"
}
pi(){
 cd R165
 export WORK=$PWD/work
 bash verify.sh
 python3 -B emulate.py "$WORK"
}
trio(){ cd R166; bash verify.sh; }
studio(){ cd R168; bash r168/check.sh; }
linux_test(){ cd R169; bash build.sh; }
room(){
 mkdir room
 cd room
 unzip -q ../R167/miniMIDI-R167.zip
 cd MIDI-Room
 node unit.mjs
 node duet.cjs
}
views(){
 cmp R165/hat.hpp R169/inputs/R162/hat.hpp
 g++ -std=c++17 -I R165 "$src/follow.cpp" -o follow
 ./follow
 node "$src/views.cjs"
}
run common bash R164/smoke.sh
run pi pi & pa=$!
run trio trio & pb=$!
run linux linux_test & pc=$!
run jni bash R170/host.sh
run room room
run studio studio
wait "$pa"
wait "$pb"
wait "$pc"
run transfer bash "$src/transfer.sh"
run views views
python3 "$src/compare.py" "$inputs" "$tmp" | tee log/compare.txt
