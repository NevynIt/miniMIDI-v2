const fs=require('fs'), assert=require('assert')
const api=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('out/synth.wasm'))).exports
api._initialize()
const ref=fs.readFileSync('out/reference.pcm')
let pos=0
for(let g=0;g<4;g++)for(let rate=0;rate<2;rate++){
 const ptr=api.render(g,5,rate,1,40)
 for(const [p,size] of [[ptr,96000],[api.values(),96000],[api.history(),18000]]){
  assert(p && Buffer.from(api.memory.buffer,p,size).equals(ref.subarray(pos,pos+size)))
  pos+=size
 }
 const h=new Uint32Array(api.memory.buffer,api.history(),4500)
 for(let t=0;t<1500;t++)assert.equal(h[t*3],((t+1)*32*Math.round(5*2**32/48000))>>>0)
}
assert.equal(pos,ref.length)
console.log('384000 PCM and modulation pairs, 12000 state records identical')
