const fs=require('fs'), assert=require('assert')
const api=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('out/synth.wasm'))).exports
api._initialize()
const ref=fs.readFileSync('out/trace.bin')
for(let bad=0;bad<4;bad++){
 const ptr=api.render(48,bad)
 assert(ptr)
 assert.equal(new Int32Array(api.memory.buffer,ptr,1)[0],[0,4,3,5][bad])
 if(!bad){
  const read=(addr,n)=>Buffer.from(api.memory.buffer,addr,n)
  assert(Buffer.concat([read(ptr,120),read(api.audio(),96000)]).equals(ref))
 }
}
console.log('5 trace rows, 48000 samples and 3 rejection codes match')
