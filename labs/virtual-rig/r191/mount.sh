#!/bin/sh
set -eu
cd "$(dirname "$0")"/..
dest=build/hosted-r191/build
test -d "$dest/r11"
cp r11/hosted.mjs r11/server.mjs "$dest/r11/"
mkdir -p "$dest/r191"
cd /mnt/data/Circuit/R191
cp index.html app.js sound.js player.wasm proof.json fflate.js notices.txt fflate.txt "$OLDPWD/$dest/r191/"
