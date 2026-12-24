import {readFileSync as read} from 'node:fs'
import assert from 'node:assert/strict'
import {Performance,assets,validAction,fingerprint} from './web/performance.mjs'
const files=assets.map(name=>read('web/'+name))
const module=new WebAssembly.Module(read('web/player.wasm'))
const p=new Performance(module,files)
function act(...op){
  assert(validAction(op,0))
  assert.equal(p.apply(op),'',JSON.stringify(op))
}
for(const op of [['command',7,11],['edit',35,1,33],['edit',34,0,9],['edit',34,7,1],['midi',104,144,61,97],['edit',32,64,80]])assert(!validAction(op,0))
for(let i=16;i<152;i++){
  act('slot',1,i)
  act('midi',101,144,i<144?60:36,110)
  let peak=0
  for(let j=0;j<23;j++)for(const s of p.block())peak=Math.max(peak,Math.abs(s))
  assert(peak>0,i)
  act('command',1,0);act('command',2,0)
}
console.log('Room renderer 128 GM presets and 8 kits, bounded command validation passed')
act('slot',10,5)
for(let i=0;i<8;i++){
  act('edit',30,i,0)
  for(let j=0;j<8;j++){
    for(const level of [0,100]){
      act('edit',32,8*i+j,level)
      act('midi',101,153,36+j,110)
      assert.equal(p.block().some(Boolean),level!==0)
      act('command',1,0);act('command',2,0)
    }
  }
}
console.log('64 drum trims silent at 0 and active at 100')
for(let i=2;i<6;i++){
  p.open(files[i])
  assert(p.x.cmd(31))
  act('command',3,1)
  let max=0,ms=0,signal=0
  for(let j=0;j<200;j++){
    const t=performance.now()
    const hash=fingerprint(p.block())
    const elapsed=performance.now()-t
    if(hash)signal++
    ms+=elapsed
    max=Math.max(max,elapsed)
  }
  assert(signal)
  console.log(assets[i],signal,'nonzero fingerprints / 200, ms mean / max per 20ms block', (ms/200).toFixed(3),max.toFixed(3))
}
console.log('linear bytes',p.x.memory.buffer.byteLength,'player',p.view(0)[41],'input bytes',files.reduce((sum,f)=>sum+f.length,0))
