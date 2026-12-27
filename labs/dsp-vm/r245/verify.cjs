const fs=require('fs'), assert=require('assert')
const api=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('out/synth.wasm'))).exports
api._initialize()
const ref=fs.readFileSync('out/reference.pcm')
let pos=0
for(let g=0;g<3;g++){
 pos+=128
 const ptr=api.render(g,80,32)
 for(const [p,size] of [[ptr,96000],[api.history(),24000]]){
  assert(p && Buffer.from(api.memory.buffer,p,size).equals(ref.subarray(pos,pos+size)))
  pos+=size
 }
 const trace=new Uint32Array(api.memory.buffer,api.history(),6000)
 for(let t=0;t<1500;t++){
  const level=t<1050?Math.min(2048,(t+1)*1024):Math.max(0,2048-(t-1049)*32)
  assert.equal(trace[t*4+1],level)
  assert.equal(trace[t*4+2],t<1050?2048:level)
 }
}
assert.equal(pos,ref.length)
console.log('144000 PCM and 4500 envelope/phase/voice rows identical')
