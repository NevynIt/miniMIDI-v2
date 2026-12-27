const fs=require('fs'), assert=require('assert')
const api=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('out/synth.wasm'))).exports
api._initialize()
const lines=[]
for(const order of [0,1])for(const partial of [0,1]){
 const ptr=api.render(112,32,order,partial)
 assert(ptr)
 for(let i=0;i<5;i++) lines.push(new Int32Array(api.memory.buffer,ptr+24*i,6).join(' '))
}
assert.equal(lines.join('\n')+'\n',fs.readFileSync('out/trace.txt','utf8'))
console.log('20 native/WASM revisions match')
