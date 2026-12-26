#!/bin/bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
javac --release 8 -cp out/host -d out/host "$here/Exchange179.java"
(cd out/host; java -Xcheck:jni -Djava.library.path=. org.minimidi.crossing.Exchange179)
python3 "$here/inject.py"
r=rp/runtime
g++ ${FLAGS:-} -std=c++20 -O2 -DHOST -DCROSSING_SMALL -I"$here" -I$r -I$r/vendor/r160 -Irp suite.cpp rp/control.cpp $r/*.cpp $r/vendor/r159/engine.cpp $r/vendor/r160/src/*.cpp -o test
(cd out/host && ../../test "$1" Chain.mmp)
(cd out/host
 java -Xcheck:jni -Djava.library.path=. org.minimidi.crossing.Probe reopen | sed "s/WASM return/RP return/"
 java -Xcheck:jni -Djava.library.path=. org.minimidi.crossing.Exchange179 check)
for cpu in cortex-m0plus cortex-m33; do
 arm-none-eabi-g++ -mcpu="$cpu" -mthumb -mfloat-abi=soft -DCROSSING_SMALL -Os -fstack-usage -std=c++20 -fno-exceptions -fno-rtti -I$r -I$r/vendor/r160 -c "$here/footprint.cpp" -o "$cpu.o"
 echo "$cpu object probe, bytes in hex"
 arm-none-eabi-nm -S "$cpu.o" |grep -E ' [BD] (medium|device|player)$'
 sort -t$'\t' -k2,2rn "$cpu.su"|head -1|sed 's|^.*/||'
done
g++ -std=c++20 -O2 -DCROSSING_SMALL -I"$here" -I$r -I$r/vendor/r160 rp/pack.cpp rp/control.cpp $r/*.cpp $r/vendor/r159/engine.cpp $r/vendor/r160/src/*.cpp -o packtest
./packtest "$1"
