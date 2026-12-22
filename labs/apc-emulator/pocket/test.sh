#!/bin/bash
set -euo pipefail
source "$(dirname "$0")/env.sh"
mkdir -p out/tests
native g++ -I"$JAVA_HOME/include" -I"$JAVA_HOME/include/linux" -o "$ROOT/out/libminimidi.so"
javac --release 8 -d out/tests app/Synth.java tests/Smoke.java
java -Xcheck:jni -Djava.library.path=out -cp out/tests org.minimidi.portable.Smoke out/jni.pcm
APC="$BASE" TARGET="$ROOT/out/reference" bash engine/build-engine.sh
out/reference >out/reference.pcm
cmp out/{reference,jni}.pcm
sha256sum out/*.pcm
