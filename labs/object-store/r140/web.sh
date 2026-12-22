#!/bin/bash
# Render the four-second R142 scores on demand, from generated Tide only.
set -euo pipefail
cd "$(dirname "$0")"
b="$1/r140"
mkdir -p "$b"
for pin in '274649dc384f labs/mmedia/r134 labs/mmedia/r142 labs/dsp-vm/sampler' 'e39b2fb44d33 labs/object-store/r138/fixture.hpp' '4d5226ef6dd7 labs/mmedia/r139/reference.cpp'; do
 git -C ../../.. archive $pin |tar xC "$b"
done
l="$b/labs"
em++ -std=c++17 -Oz -fno-exceptions -fno-rtti -Werror -Wall -Wextra \
 -I"$l/object-store/r138" -I"$l/dsp-vm" -I"$l/mmedia/r134" -DR134_SMALL -DR14 -I"$l/mmedia/r142" -DR12_PAGES=64 \
 -sSTANDALONE_WASM=1 -sFILESYSTEM=0 --no-entry -sSTACK_SIZE=65536 -sINITIAL_MEMORY=8388608 \
 "$l/mmedia/r139/reference.cpp" -o "$b/score.wasm"
node - "$b/score.wasm" <<'JS'
const fs=require('node:fs');
const input=fs.readFileSync(process.argv[2]);
const engine=new WebAssembly.Instance(new WebAssembly.Module(input)).exports;
engine._initialize();
const rows=fs.readFileSync('results/vectors.txt','utf8').trim().split('\n').slice(1);
if(rows.length!==150)throw Error("Missing R142 vectors");
for(const [idx,line] of rows.entries()){
 let a=line.split(' ');
 const pos=engine.reference(Math.floor(idx/25),+a[1],a[1]==='3'?1:+a[2],parseInt(a.at(-1),16));
 if(!pos)throw Error(line);
}
console.log(rows.length+' offline WASM renders matched all vectors');
JS
