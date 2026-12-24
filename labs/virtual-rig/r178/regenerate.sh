#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
source android/env.sh
mkdir -p gold pack android/out android/assets
(cd android; bash host.sh; bash mobile-test.sh; sed -n '15,23p' build.sh |bash)
cp android/out/host/{After.mmp,take.pcm,events.bin} gold/
cp -R android/content/{*.mmp,LICENSE.txt,GM} android/deps/reference/Crossing.mmp android/assets/Pocket.pcm pack/
cp android/deps/reference/actions.inc .
bash build.sh
bash build.sh android arm
cp -R android/out/{control.cpp,runtime,replay.cpp,player.js,player.wasm,player.so,player-m33.o,small,packtest,drum-power.csv} .
node test.cjs
cp Return.mmp AAEEA.mmp android/out/host/
javac --release 8 -cp android/out/host -d android/out/host Exchange.java
(cd android/out/host; java -Djava.library.path=. org.minimidi.crossing.Probe check; java -Djava.library.path=. org.minimidi.crossing.Exchange)
cp android/out/host/Android.mmp .
bash verify.sh
