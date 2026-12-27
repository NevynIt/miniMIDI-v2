const fs=require('fs'), assert=require('assert')
const api=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('out/synth.wasm'))).exports
api._initialize()
const ref=fs.readFileSync('out/reference.pcm')
let pos=64
for(let g=0;g<3;g++)for(let change=0;change<=1;change++){
 const ptr=api.render(g,60,change)
 for(const [p,size] of [[ptr,96000],[api.history(),18000]]){
  assert(p && Buffer.from(api.memory.buffer,p,size).equals(ref.subarray(pos,pos+size)))
  pos+=size
 }
 const h=new Uint32Array(api.memory.buffer,api.history(),4500)
 for(let t=0;t<1500;t++){
  assert.equal(h[3*t],32*t%16384)
  assert.equal(h[3*t+1],(32*t*178957)>>>0)
  assert.equal(h[3*t+2],[7200,590,10][g]*(change&&t>=600?2:1))
 }
}
assert.equal(pos,ref.length)
console.log('288000 PCM samples, 9000 phase, head and base records identical')
