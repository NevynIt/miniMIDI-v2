const assert = require('node:assert/strict')
const {readFileSync:read,writeFileSync:write} = require('node:fs')
const wasm=new WebAssembly.Module(read('build/check.wasm'))
assert.deepEqual(WebAssembly.Module.imports(wasm),[])
const ref=read('reference/Crossing.mmp')
const player=new WebAssembly.Instance(wasm).exports
player._initialize()
const memory=Buffer.from(player.memory.buffer)
const compare=(file,address,n)=>{
  const gold=read('build/'+file)
  assert.equal(gold.length,n)
  const data=memory.subarray(address,address+n)
  if(!gold.equals(data))throw Error(file+' at byte '+data.findIndex((v,i)=>v!==gold[i]))
}
for(const chunk of [1,48,127,256,480]){
  ref.copy(memory,player.input())
  assert.equal(player.start(ref.length,chunk),0,'reference check '+chunk)
  compare('events.bin',player.trace(),player.rows()*12)
  compare('take.pcm',player.audio(),400000*4)
  compare('After.mmp',player.output(),player.sizeOut())
  console.log('WASM block',chunk,'exact events, stereo and saved project. Player bytes',player.footprint())
}
const after=read('build/After.mmp')
after.copy(memory,player.input())
const n=player.change(after.length)
assert(n)
write('build/Return.mmp',memory.subarray(player.result(),player.result()+n))
