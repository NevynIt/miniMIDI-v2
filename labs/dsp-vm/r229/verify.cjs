const fs=require('fs'), assert=require('assert')
const api=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('out/synth.wasm'))).exports
api._initialize()
const ref=fs.readFileSync('out/reference.pcm')
assert.equal(ref.length,576000)
for(let i=1;i<=6;i++){
 const ptr=api.render(36,80,i)
 assert(ptr && Buffer.from(api.memory.buffer,ptr,96000).equals(ref.subarray((i-1)*96000,i*96000)))
 const counts=new Uint8Array(api.memory.buffer,api.active(),1500)
 assert.equal(counts[500],i)
 assert.equal(counts[1064],0)
}
console.log('288000 identical native/WASM samples')
