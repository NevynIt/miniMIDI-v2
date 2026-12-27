const fs = require('node:fs');
const api = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('build/trace.wasm'))).exports;
console.log("case,result,row,first_hi,first_lo,rate,frames,count,pb,call,rr,event0,event1,event2,event3");
for (let id=0; id<8; ++id) {
  const result=api.replay(id,31);
  for(let i=0; i<(api.blocks()||1); ++i)
    console.log([id,result,i,...Array.from({length:12},(_,k)=>api.field(i,k)>>>0)].join(','));
}
