const fs=require('fs'),assert=require('assert')
const api=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('out/play.wasm'))).exports
api._initialize()
const ref=fs.readFileSync('out/demo')
let pos=0
for(const n of [1,3,8])for(let b=0;b<2;b++){
 const ptr=api.render(n,b)
 assert(ptr)
 const block=Buffer.concat([Buffer.from(api.memory.buffer,ptr,288000),Buffer.from(api.memory.buffer,api.history(),36000)])
 assert(block.equals(ref.subarray(pos,pos+block.length)))
 if(b)assert(block.equals(ref.subarray(pos-block.length,pos)))
 const slot=i=>block[288000+i*8]
 assert(slot(0)==48&&slot(600)==76&&slot(825)==76&&slot(1200)==204&&slot(1300)==0)
 pos+=block.length
}
assert.equal(pos,ref.length)
console.log("864000 native/WASM PCM samples and 27000 slot rows match")
