const fs=require('fs'), assert=require('assert')
const api=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('out/synth.wasm'))).exports
api._initialize()
const ref=fs.readFileSync('out/reference.pcm')
let pos=0
for(const [i,hz] of [24000,32000,48000].entries()){
 const pitch=32768<<i, ptr=api.render(pitch,i,hz)
 for(const [p,size] of [[ptr,96000],[api.history(),12000]]){
  assert(p && Buffer.from(api.memory.buffer,p,size).equals(ref.subarray(pos,pos+size)))
  pos+=size
 }
 const trace=new Uint32Array(api.memory.buffer,api.history(),3000)
 for(let b=0;b<1500;b++){
  const phase=b*32*Math.round(hz*pitch/48000)%(hz*65536)
  assert.equal(trace[b*2]*65536+trace[b*2+1],phase)
 }
}
assert.equal(pos,ref.length)
console.log('144000 PCM samples and 4500 block cursors match')
