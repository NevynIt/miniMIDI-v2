const fs=require('fs'),crypto=require('crypto'),assert=require('node:assert/strict')
const wasm=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(process.argv[2]))).exports
const bytes=Buffer.alloc(6000*300)
for(let mode=0;mode<4;mode++){
 wasm.restart()
 const samples=Buffer.from(wasm.memory.buffer,wasm.samples(),256)
 let clips=0
 for(let b=0;b<6000;b++){
  assert.equal(wasm.render(88,mode===1?127:40,65,mode===2?1:0,+(mode===3)),0)
  samples.copy(bytes,b*300)
  for(let j=0;j<11;j++)bytes.writeUInt32LE(wasm.meter(j),b*300+256+j*4)
  clips+=wasm.meter(4)+wasm.meter(5)
  if(mode===2)assert.equal(wasm.meter(2),0)
 }
 assert.equal(clips>0,mode===3)
 console.log(mode,clips,crypto.createHash('sha256').update(bytes).digest('hex'))
 fs.writeSync(3,bytes)
}
