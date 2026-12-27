#!/bin/sh
set -eu
cd "$(dirname "$0")"
base=/mnt/data/Circuit
dest=$base/R191
mkdir -p "$dest"
cp ./*.js ./*.py ./*.html ./*.cjs ./*.sha256 ./*.md ./stage.sh ../web/three/sound.js ../../../LICENSE "$dest/"
cp "$base"/R187/pack187.py "$base"/R188/tracks.py "$base"/R188/TOOLS-LICENSE "$base"/R189/rhythm.py "$base"/R190/bank.py "$dest/"
for n in 187 188 189; do cp "$base/R$n/LICENSE" "$dest/LICENSE-$n"; done
cp /mnt/data/miniMIDI-parity/R164/bin/player.wasm "$dest/"
cd "$dest"
echo '0c89a91780495e8dbc29bd1085fe7ca7a517778fc5d39e0b21f54a63d74ecb61  player.wasm' | sha256sum -c -
f=/workspace/labs/mmedia/labs/mmedia/node_modules/fflate
cp "$f/umd/index.js" fflate.js
cp "$f/LICENSE" fflate.txt
cat LICENSE TOOLS-LICENSE > notices.txt
sha256sum -c dependencies.sha256
python3 -B evidence.py > native.txt
mkdir -p site
cp index.html app.js sound.js player.wasm proof.json fflate.js notices.txt fflate.txt site/
