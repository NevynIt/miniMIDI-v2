const fs=require('fs'),assert=require('assert')
const api=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('out/synth.wasm'))).exports
api._initialize()
const ref=fs.readFileSync('out/reference.pcm')
let pos=320
for(let k=1;k<=5;k++)for(let d=0;d<2;d++){
 const ptr=api.render(k,100,d)
 assert(ptr)
 for(const [p,size] of [[ptr,192000],[api.history(),36000]]){
  assert(Buffer.from(api.memory.buffer,p,size).equals(ref.subarray(pos,pos+size)))
  pos+=size
 }
}
assert.equal(pos,ref.length)
console.log('Native/WASM matched 960000 samples and 30000 blocks')
