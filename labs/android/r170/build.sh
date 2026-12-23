#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
source env.sh
bash inputs.sh
python3 mobile-runtime.py
umask 077
export TZ=UTC
mkdir -p out/{dex,java} assets
cp deps/reference/Crossing.mmp assets/
cp content/*.mmp content/GM/*.sf2 content/GM/GPL-2.txt assets/
python3 bank.py
cp deps/app/assets/NDK-libcxx.txt assets/
cat deps/runtime/vendor/*/LICENSE deps/runtime/vendor/r157/GRIDPICO-LICENSE deps/runtime/vendor/r159/NOTICE.md deps/mmedia/LICENSE deps/reference/LICENSE.txt content/LICENSE.txt content/GM/NOTICE.txt >assets/NOTICE.txt
cp deps/{controller.cjs,apc-key-25.js} out/
(cd out; patch -s -p1 <../sweep.patch; NODE_PATH=/opt/emsdk/upstream/emscripten/node_modules:${NODE_PATH:-} node controller.cjs) >out/apc.js
python3 - <<'PY'
from pathlib import Path
html=Path('player.html').read_text().replace('<!--gm-->',Path('out/gm.html').read_text())
for f in ['out/apc.js','player.js','deps/legacy.js']:
    html=html.replace('/*'+f+'*/',Path(f).read_text().replace("  $('#zoom').hidden=true;",""))
Path('assets/index.html').write_text(html)
PY
aapt2 compile --dir res -o out/res.zip
aapt2 link -I "$JAR" -A assets --manifest AndroidManifest.xml --java out/java -o out/template.apk out/res.zip
rm -rf out/classes
mkdir out/classes
javac --release 8 -cp "$JAR" -d out/classes src/*.java out/java/org/minimidi/crossing/R.java
d8 --min-api 26 --lib "$JAR" --output out/dex out/classes/org/minimidi/crossing/*.class
KEY="${KEY:-$HOME/.minimidi-portable-test.p12}"
if ! test -f "$KEY";then
 keytool -genkeypair -keystore "$KEY" -alias minimidi-test -keyalg RSA -keysize 3072 -storepass android -validity 3650 -dname "CN=miniMIDI local test"
fi
for abi in arm64-v8a x86_64;do
 bash native.sh "$abi" "${1:-}"
 cp out/template.apk out/base.apk
 (cd out; touch -t 202612220000 "lib/$abi/libcrossing.so" dex/classes.dex
  zip -q -X -0 base.apk "lib/$abi/libcrossing.so"; zip -q -X -j base.apk dex/classes.dex)
 zipalign -f -P 16 4 out/base.apk out/aligned.apk
 apk=out/Crossing-$abi.apk
 apksigner sign --ks "$KEY" --ks-pass pass:android --v4-signing-enabled false --out "$apk" out/aligned.apk
 apksigner verify --verbose --print-certs "$apk"
 zipalign -c -P 16 4 "$apk"
 aapt2 dump badging "$apk" |grep -E '^(package:|minSdkVersion|targetSdkVersion|native-code|launchable-activity)'
 aapt2 dump permissions "$apk"
 readelf -Wl "out/lib/$abi/libcrossing.so" |awk '/LOAD/{print; n++; if($NF!="0x4000") exit 1}END{if(!n)exit 1}'
 size "out/lib/$abi/libcrossing.so"
 sha256sum "$apk"
done
