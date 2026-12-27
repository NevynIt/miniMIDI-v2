const fs=require('fs'),assert=require('node:assert/strict')
const wasm=new WebAssembly.Module(fs.readFileSync('build/slice.wasm'))
assert.deepEqual(WebAssembly.Module.imports(wasm),[])
const x=new WebAssembly.Instance(wasm).exports
const saved=[]
for(const [patch,late] of [[32,96],[32,16],[48,16]]){
 assert.equal(x.replay(patch,late),0)
 const rows=new Uint32Array(x.memory.buffer,+x.rows,96*12)
 const pcm=new Int16Array(x.memory.buffer,+x.pcm,96*64)
 saved.push(pcm.slice())
 for(let i=0;i<96;i++){
  const block=rows.slice(i*12,i*12+12)
  assert.equal(block[2],+(i>=patch))
  assert.equal(block[5],i<64?1:2)
  assert.equal(block[8],+(i===late))
  assert.equal(block[9],i+1-(i>=late))
  console.log([...block,...pcm.slice(64*i,64*i+64)].join(','))
 }
}
assert.deepEqual(saved[0],saved[1])
let different=0
for(let i=0;i<6144;i++){
 const swapped=i>=32*64&&i<48*64
 assert.equal(saved[1][i],saved[2][swapped?i^1:i])
 different+=saved[1][i]!==saved[2][i]
}
assert(different)
assert(x.replay(0,16))
assert(x.replay(96,16))
for(let i=1;i<=95;i++)assert.equal(x.replay(i,i),0)
console.error('PASS 95 edit boundaries, overrun preserves PCM, swapped samples',different,'WASM bytes',x.memory.buffer.byteLength)
