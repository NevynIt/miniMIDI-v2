const fs=require('fs'), assert=require('assert')
const api=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('out/synth.wasm'))).exports
api._initialize()
const ref=fs.readFileSync('out/reference.pcm')
let pos=0
for(let i=0;i<4;i++){
 const ptr=api.render(69,i===3?89:100,i%3)
 for(const [p,size] of [[ptr,96000],[api.history(),24000]]){
  assert(p && Buffer.from(api.memory.buffer,p,size).equals(ref.subarray(pos,pos+size)))
  pos+=size
 }
 const trace=new Uint32Array(api.memory.buffer,api.history(),6000)
 for(let t=0;t<1177;t++)assert.equal(trace[t*4+2],(t+1)*32%1200)
}
assert.equal(pos,ref.length)
console.log('192000 PCM samples and 6000 block records identical')
