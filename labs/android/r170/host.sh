#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
source env.sh
bash inputs.sh
python3 mobile-runtime.py
mkdir -p out/host
r=out/runtime
g++ -std=c++20 -O2 -fPIC -shared -I"$JAVA_HOME/include" -I"$JAVA_HOME/include/linux" -I$r -I$r/vendor/r160 -I$r/vendor/r161 -Ideps -Ideps/reference -Ideps/mmedia/r134 -Ideps/dsp-vm -DR134_SMALL src/*.cpp $r/*.cpp $r/vendor/r159/engine.cpp $r/vendor/r160/src/*.cpp out/replay.cpp -o out/host/libcrossing.so
javac --release 8 -d out/host src/Engine.java Probe.java
cp deps/reference/{Crossing.mmp,Wood.wav} deps/Full.mmp out/host/
(cd out/host; java -Xcheck:jni -Djava.library.path=. org.minimidi.crossing.Probe)
