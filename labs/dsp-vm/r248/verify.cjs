const fs=require('fs'), assert=require('assert')
const api=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('out/synth.wasm'))).exports
api._initialize()
const ref=fs.readFileSync('out/reference.pcm')
let pos=0
for(let i=0;i<3;i++){
 const ptr=api.render(+(i!==0),55,i===2?20:19)
 for(const [p,size] of [[ptr,96000],[api.history(),18000]]){
  assert(p && Buffer.from(api.memory.buffer,p,size).equals(ref.subarray(pos,pos+size)))
  pos+=size
 }
}
assert.equal(pos,ref.length)
console.log('144000 PCM samples and 4500 block records identical')
