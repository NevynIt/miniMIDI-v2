const fs=require('fs'),assert=require('assert')
const api=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('out/synth.wasm'))).exports
api._initialize()
const ref=fs.readFileSync('out/reference.pcm'),audio=[]
let pos=64
for(let g=0;g<3;g++)for(let mute=0;mute<2;mute++){
 const ptr=api.render(g,80,mute)
 assert(ptr)
 audio.push(new Int16Array(api.memory.buffer,ptr,96000).slice())
 for(const [p,size] of [[ptr,192000],[api.history(),36000]]){
  assert(Buffer.from(api.memory.buffer,p,size).equals(ref.subarray(pos,pos+size)))
  pos+=size
 }
}
assert.equal(pos,ref.length)
for(let i=0;i<96000;i++){
 assert.equal(audio[2][i],Math.max(-32768,Math.min(32767,audio[0][i]+audio[4][i])))
 assert.equal(audio[5][i],i>=24000&&i<32000?0:audio[4][i])
}
assert(audio[5].slice(32000).some(Boolean))
console.log('Native/WASM matched 576000 samples and 18000 blocks, retained tail exact')
