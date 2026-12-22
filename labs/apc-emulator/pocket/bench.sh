#!/bin/bash
set -e
source "$(dirname "$0")/env.sh"
(
cd "$BASE"
g++ -std=c++20 -O3 -I. -Ibuild/r101 -I../patchbay/include -I../sequencer/include \
  -DAPC_LIVE_SAMPLES=1 -DAPC_R105=1 -DPATCHBAY_FIXED16=1 -fno-exceptions -fno-rtti \
  "$ROOT/bench.cpp" ../patchbay/src/engine.cpp ../sequencer/src/{editor,player,transport,record}.cpp -o "$ROOT/out/bench"
)
out/bench
node <<'JS'
const e=new WebAssembly.Instance(new WebAssembly.Module(require("fs").readFileSync("out/pocket.wasm"))).exports;
e._initialize()
const lights=new Uint8Array(e.memory.buffer,e.lights(),248)
for(let run=0;run<6;run++){
  let total=0,start=performance.now();
  e.sendEvent(-2);
  for(let i=0;i<4000;++i)total=(total+e.render()+lights[i%248])>>>0;
  console.log("WASM",total,(performance.now()-start).toFixed(2),"ms")
}
JS
