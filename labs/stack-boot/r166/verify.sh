#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
if [[ -f SHA256SUMS ]];then sha256sum --quiet -c SHA256SUMS;fi
unset PROJECT
bash build.sh
c=inputs/common
u=$c/runtime
inc=(-std=c++20 -O2 -Wall -Wextra -Werror -I. -Ibuild/rp -Ibuild/rp/build/inputs -Ibuild/rp/build/inputs/r112 -I$u -I$u/vendor/r160 -I$c/reference)
python3 harness.py
g++ "${inc[@]}" -r -nostdlib "$u"/*.cpp "$u"/vendor/r159/engine.cpp "$u"/vendor/r160/src/*.cpp -o build/player.o
boards=(unused r9_weact waveshare_rp2040_zero yd163)
names=(unused WeAct-RP2350B RP2040-Zero YD-RP2040)
for i in 1 2 3;do
 b=${boards[i]}
 dir=build/test$i
 out=build/release/${names[i]}
 mkdir -p "$dir"/{reference,build}
 g++ "${inc[@]}" -DHOST -DR163_BOARD=$i build/cross.cpp build/player.o -o build/run$i
 g++ "${inc[@]}" -DR163_BOARD=$i targets.cpp build/player.o -o build/target$i
 cp "$c"/reference/{actions.inc,Crossing.mmp,Wood.wav,Dusk.wav} "$dir/reference/"
 cp "$c/bin/check.wasm" "$dir/build/"
 (
  python3 audit.py "$b" "$c/reference/Crossing.mmp"
  bash emu.sh "$b"
  echo "Native simulated I/O, R164 full test media"
  (cd "$dir"
   ../run$i reference/Crossing.mmp 48
   cp After.mmp take.pcm events.bin build/
   sha256sum -c ../../inputs/common/results/baseline.sha256
   node ../../inputs/common/wasm.cjs
   cmp build/Return.mmp ../../inputs/common/reference/Return.mmp
   ../run$i build/Return.mmp
   sha256sum After.mmp build/Return.mmp events.bin take.pcm)
  echo "Native simulated I/O, deployed RAM quotas"
  build/target$i "$c/reference/Crossing.mmp" build/$b/descriptor "$dir/dump"
  rm -f "$dir/short.mmp"
  python3 receive.py "$dir/dump" "$dir/short.mmp"
  build/target$i "$dir/short.mmp"
  sha256sum "$dir/short.mmp"
  PROJECT="$dir/build/Return.mmp" bash build.sh "$b" > "$dir/alternate.log"
  bash emu.sh "$b" "$dir/take.pcm"
 ) |tee "$out/results.txt"
 if [[ -d artifacts ]];then
   cmp "$out/${names[i]}-Crossing-v1.uf2" "artifacts/${names[i]}/${names[i]}-Crossing-v1.uf2"
 fi
 if [[ -f "results/$b.txt" ]];then diff -u "results/$b.txt" "$out/results.txt";fi
done
