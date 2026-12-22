#!/usr/bin/env bash
# Export a relocatable library from the already-tested build.
set -euo pipefail
cd "$(dirname "$0")/.."
dest=${1:?choose a fresh output directory}
mkdir "$dest"
dest=$(cd "$dest" && pwd)
rt="$dest/runtime"
mkdir -p "$rt/dsp" "$dest/factory" "$dest/reference"
cp r159/{rack,engine,voices}.hpp "$rt/"
sed 's|../src/native.cpp|r159-native.inc|' r159/engine.cpp > "$rt/engine.cpp"
cp src/native.cpp "$rt/r159-native.inc"
cp include/dsp/{numeric.hpp,midi.hpp,program.hpp,ops.inc} "$rt/dsp/"
cp build-r159/{dispatch,pitch,units,fm}.inc "$rt/"
cp build-r159/sine.inc "$rt/dsp/"
license=../../LICENSE
if [[ -f LICENSE ]];then license=LICENSE;fi
cp "$license" NOTICE.md "$rt/"
cp r159/{example.cpp,preflight.hpp,take.cpp} "$dest/reference/"
cp build-r159/{take.wasm,ref.pcm,ref.txt} "$dest/reference/"
cp build-r159/{Tines,Script,Brass,Cascade,Velvet,Kit,Hybrid}.m159 "$dest/factory"
mkdir -p "$dest/source"/{src,tools,r16/results}
cp -R r159 include "$dest/source/"
cp "$license" NOTICE.md "$dest/source/"
cp src/{native,program,vm}.cpp "$dest/source/src/"
cp tools/{fm_table,table}.py "$dest/source/tools/"
cp r16/pair.dsp "$dest/source/r16/"
cp r16/results/script.dsp "$dest/source/r16/results/"
sed 's|](|](source/r159/|g' r159/README.md > "$dest/README.md"
cp r159/results/check.txt "$dest/reference/"
cp r159/dropin.cmake "$rt/CMakeLists.txt"
cp r159/smoke.sh "$dest"
(cd "$dest" && bash smoke.sh)
