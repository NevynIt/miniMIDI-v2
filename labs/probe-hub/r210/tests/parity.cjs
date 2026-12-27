const fs = require('node:fs');
const api = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('build/controls.wasm'))).exports;
console.log("fixture,step,result,frame,device,session,kind,id,action,unit,x,y,raw,calibration,clipped,synthetic");
for (let id=0; id<4; ++id) {
  if(api.begin()) throw Error("attach");
  for(let i=0; i<api.length(id); ++i){
    const code=api.step(id,i,2100);
    for(let j=0; j<(api.size()||1); ++j)
      console.log([id,i,code,...Array.from({length:13},(_,k)=>api.field(j,k))].join(','));
  }
}
