import assert from 'node:assert/strict'
import {allocate,fixture} from './allocator.mjs'
import {createHash} from 'node:crypto'
import {readFileSync} from 'node:fs'
const one=x=>allocate([x]).nodes[0]
const source=new Set()
for(const model of ['RP2040','RP2350']){
 for(const reserve of [4096,65536]){
  const n=one(fixture(model,reserve)),i=n.image
  assert.deepEqual(n.entries.map(e=>e.id),['bus','panel','voice'])
  assert.equal(i.base,reserve===4096?0x20001000:0x20018000)
  const raw=readFileSync((process.env.BASE||'/mnt/data/Firmware')+'/'+i.path)
  assert.equal(createHash('sha256').update(raw).digest('hex'),i.sha256)
  source.add(JSON.parse(raw).source)
  for(const [k,r] of Object.entries(n.regions)){
   const sorted=r.toSorted((a,b)=>a.start-b.start)
   sorted.forEach(({start,end},j)=>{
    assert(start>=(sorted[j-1]?.end??0)&&end>start&&end<=n.board[k])
   })
  }
  console.log(model,reserve,i.base.toString(16),i.bytes)
 }
}
assert.equal(source.size,1)
function refuse(regex,edit){
 const x=fixture();edit(x.providers,x)
 assert.throws(()=>one(x),e=>{console.log('Refused',e.message);return regex.test(e.message)})
}
refuse(/gpio overlap/,p=>p.panel.fixed.gpio=[2,5])
refuse(/pioSM overlap/,p=>p.panel.fixed.pioSM=[0])
refuse(/dma overlap/,p=>p.voice.fixed.dma=[0])
refuse(/sram overlap/,p=>{p.voice.fixed.sram=4096;p.bus.fixed.sram=4160})
refuse(/missing provider/,p=>delete p.bus)
refuse(/cycle/,p=>p.bus.requires=['voice'])
refuse(/placement/,(p,x)=>x.reserve=131072)
refuse(/absent/,(p,x)=>x.profile.performance.entries[1].needs.psram=64)
refuse(/exhausted dma/,(p,x)=>{delete p.voice.fixed.dma;x.profile.board.dma=1})
refuse(/invalid gpio/,p=>p.panel.fixed.gpio=[2,30])
refuse(/invalid sram/,p=>p.bus.fixed.sram=4097)
assert.throws(()=>allocate([fixture(),fixture()]),/duplicate node/)
const x=fixture()
x.profile.board.sram=6656
delete x.providers.panel.fixed.gpio
assert.deepEqual(one(x).entries[1].placement.gpio,[0,1])
x.profile.board.sram--
assert.throws(()=>one(x),/exhausted sram/)
const y=fixture('RP2350',4096,true)
assert.equal(one(y).regions.psram[0].end,8192)
y.roots=['bus']
assert.equal(one(y).image,null)
console.log('Exact fit, one byte short, automatic GPIO, expanded PSRAM, closure and independent nodes passed')
