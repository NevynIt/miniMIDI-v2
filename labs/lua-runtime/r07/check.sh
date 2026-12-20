#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
b=$PWD/build-r07
mkdir -p "$b"/{score,dsp/build-r05,patch,results,usb}
extract(){
 git -C ../.. archive "$1:labs/$2" "${@:4}" | tar -C "$b/$3" -x
}
extract b7df872a2384 sequencer score include src studio/project.hpp r04/{project.hpp,fixtures,README.md}
extract b7aeb688baa3 dsp-vm dsp r05/{prepare.py,bindings.json,control.hpp,results/trace.csv} examples/{ensemble.rack,echo.dsp}
extract abd3ff60a6b2 patchbay patch include src r06
extract af7300e19038 usb-descriptors usb studio/{AFTER.MMS,afterglow.lua}
python3 -B "$b/dsp/r05/prepare.py" "$b/score"
flags=(-std=c++20 -O2 -DPATCHBAY_FIXED16=1 -I"$b"/{patch/include,patch/r06,score,score/include,dsp/r05,dsp/build-r05})
core=("$b"/patch/src/engine.cpp "$b"/score/src/{editor,player,record,transport}.cpp)
c++ "${flags[@]}" "$b/patch/r06/replay.cpp" "${core[@]}" -o "$b/replay"
"$b/replay" > "$b/native.csv"
python3 -B "$b/patch/r06/verify.py" "$b"
for f in trace windows; do cmp "$b/results/$f.csv" "$b/patch/r06/results/$f.csv"; done
tar -C "$b" -xf vendor/lua-5.4.8.tar.gz
(cd "$b/lua-5.4.8/src" && make -s -j4 liblua.a lua)
python3 -B r07/score.py
for file in installed.json afterglow.sqc; do cmp "r07/$file" "$b/$file"; done
c++ "${flags[@]}" -Wall -Wextra -I"$b/lua-5.4.8/src" r07/play.cpp "${core[@]}" "$b/lua-5.4.8/src/liblua.a" -lm -o "$b/play"
"$b/play" > "$b/events.csv"
for name in straight jump; do "$b/play" "$name" > "$b/$name.csv"; done
"$b/play" edit <r07/edit.lua >"$b/edit.csv"
sed "s/^edit,/afterglow,/" "$b/edit.csv" | cmp - "$b/events.csv"
python3 -B r07/verify.py
cmp r07/expected.csv "$b/expected.csv"
