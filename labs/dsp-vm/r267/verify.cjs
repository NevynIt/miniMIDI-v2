const fs=require('fs'),assert=require('assert')
const api=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('out/synth.wasm'))).exports
api._initialize()
const ref=fs.readFileSync('out/reference.pcm')
let pos=16*276
for(let k=0;k<2;k++)for(let d=0;d<2;d++){
 const ptr=api.render(k,192,d)
 assert(ptr)
 for(const [p,size] of [[ptr,96000],[api.history(),12000]]){
  assert(Buffer.from(api.memory.buffer,p,size).equals(ref.subarray(pos,pos+size)))
  pos+=size
 }
}
assert.equal(pos,ref.length)
console.log('Native/WASM matched 192000 samples and 6000 block traces')
