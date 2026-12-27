const fs=require('fs'), assert=require('assert')
const api=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('out/synth.wasm'))).exports
api._initialize()
const ref=fs.readFileSync('out/reference.pcm')
let pos=0
for(const [start,stop] of [[0,0],[280,820],[280,1000]]){
 const ptr=api.render(96,start,stop)
 for(const [p,size] of [[ptr,96000],[api.history(),6000]]){
  assert(p && Buffer.from(api.memory.buffer,p,size).equals(ref.subarray(pos,pos+size)))
  pos+=size
 }
}
assert.equal(pos,ref.length)
console.log('144000 PCM and 4500 block records identical')
