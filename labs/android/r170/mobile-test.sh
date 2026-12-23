#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
source env.sh
mkdir -p assets
python3 bank.py
javac --release 8 -cp out/host -d out/host MobileProbe.java
cp content/GM/*.sf2 assets/Pocket.pcm content/*.mmp out/host
cd out/host
java -Xcheck:jni -Djava.library.path=. org.minimidi.crossing.MobileProbe
