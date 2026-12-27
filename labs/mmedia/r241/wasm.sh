set -eu
cd "$(dirname "$0")"
src=$PWD
w=${WORK:?run check.sh first}
if ! command -v emcc >/dev/null;then source /opt/emsdk/emsdk_env.sh >/dev/null;fi
for i in pcm ratio;do emcc -Oz -I"$w" -c "$w/$i.c" -o "$w/$i.wasm.o";done
em++ -I"$w" -std=c++17 -DR134_SMALL -DR14 -DR12_PAGES=8 -fno-exceptions -fno-rtti -Oz -sNODERAWFS=1 -sSTACK_SIZE=131072 -sENVIRONMENT=node media.cpp test.cpp "$w"/{pcm,ratio}.wasm.o -o "$w/test.cjs"
cd "$w"
mkdir -p wasm
cp Light.sf2 Wood.* wasm/
cd wasm
node ../test.cjs >trace.csv
for i in trace.csv score.mid sound.mmi wood.mmi stereo.wav; do cmp "$i" "../$i"; echo "$i WASM exact"; done
cd "$src"
em++ -I"$w" -std=c++17 -DR134_SMALL -DR14 -DR12_PAGES=8 -fno-exceptions -fno-rtti -Oz -sFILESYSTEM=0 -sSTANDALONE_WASM=1 --no-entry -sINITIAL_MEMORY=2097152 -sSTACK_SIZE=65536 media.cpp probe.cpp "$w/pcm.wasm.o" -o "$w/probe.wasm"
node embed.mjs "$w" >"$w/probe.js"
if test -f probe.js; then cmp probe.js "$w/probe.js"; fi
