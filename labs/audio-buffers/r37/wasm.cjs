const assert = require("node:assert/strict");
const fs = require("node:fs");
require("../build/r37/node.js")().then(m=>{
  for(let i=0;i<2;++i){
    const base=m._rehearse();
    assert(base);
    const got=Buffer.from(m.HEAPU8.subarray(base,base+7500*1024));
    assert(got.equals(fs.readFileSync("build/r37/ref.bin")));
  }
  console.log("WASM reproduced all 3,840,000 channel values twice.");
}).catch(e=>{console.error(e);process.exitCode=1;});
