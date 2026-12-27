const fs=require('fs'), assert=require('assert')
const api=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('out/synth.wasm'))).exports
api._initialize()
const lines=[]
for(let i=0;i<3;i++){
 const ptr=api.render(61,12,i,60)
 assert(ptr)
 const data=new Uint8Array(api.memory.buffer,ptr,660)
 for(let t=0;t<4;t++)for(let j=1;j<=data[t*165];j++){
  const p=t*165+j*5
  lines.push([i,t,...data.slice(p,p+5)].join(' '))
 }
}
assert.deepEqual(lines,fs.readFileSync('out/trace.txt','utf8').trim().split('\n').slice(7))
console.log(lines.length,'native/WASM ordered messages match')
