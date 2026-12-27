const fs=require('fs'),assert=require('assert')
const api=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('out/synth.wasm'))).exports
api._initialize()
const ref=fs.readFileSync('out/reference.pcm')
let pos=256
for(const k of [0,60,103]){
 const ptr=api.render(k,60,8000)
 assert(ptr)
 for(const [p,size] of [[ptr,96000],[api.history(),576000]]){
  assert(Buffer.from(api.memory.buffer,p,size).equals(ref.subarray(pos,pos+size)))
  pos+=size
 }
}
assert.equal(pos,ref.length)
console.log('Native/WASM matched 144000 samples and six trace fields per frame')
