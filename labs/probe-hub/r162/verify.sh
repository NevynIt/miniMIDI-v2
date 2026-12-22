#!/bin/bash
set -euo pipefail
ulimit -c 0
src=$(cd "$(dirname "$0")" && pwd)
export OUT=${OUT:-"$src/build"}
export INPUTS=${INPUTS:-"$src/inputs"}
if [[ ! -d "$INPUTS" ]]; then INPUTS=/mnt/data/miniMIDI-parity; fi
mkdir -p "$OUT"
cd "$OUT"
a="$INPUTS/R158"
b="$INPUTS/R159/runtime"
c="$INPUTS/R160/runtime"
cc=("${CXX:-g++}" -Wall -Wextra -Werror -fno-exceptions -fno-rtti)
flags=(-O2)
if [[ ${SAN:-0} == 1 ]]; then
    flags=(-O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie)
fi
"${cc[@]}" -std=c++20 "${flags[@]}" -c "$b/engine.cpp" -o engine.o
"${cc[@]}" -std=c++17 "${flags[@]}" -I"$a" -I"$b" "$src/replay.cpp" engine.o -o replay
./replay > replay.txt
tail -2 replay.txt
python3 "$src/capture.py"
"${cc[@]}" -std=c++17 "${flags[@]}" -I"$c" "$src/clock_test.cpp" "$c"/src/*.cpp -o clock
./clock > clock.txt
tail -1 clock.txt
"${cc[@]}" -std=c++17 "${flags[@]}" -DHAT_MOCK_CALLS -I"$src/test" "$src/drivers.cpp" -Wl,--wrap={open,close,ioctl,write,flock} -o drivers
if nm -u drivers | grep -E ' (open|open64|ioctl|write|flock)@'; then exit 1; fi
./drivers | tee drivers.txt
if [[ -f "$src/evidence/replay.txt" ]]; then
    diff <(sed '/^Surface=/d' "$src/evidence/replay.txt") <(sed '/^Surface=/d' replay.txt)
    diff "$src/evidence/clock.txt" clock.txt
    diff "$src/evidence/drivers.txt" drivers.txt
    sha256sum --quiet -c "$src/evidence/ram.sha256"
fi
