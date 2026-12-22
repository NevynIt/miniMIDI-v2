import {readFileSync as read} from 'node:fs'
import {strict as assert} from 'node:assert'
import {Performance,instantiate,fingerprint,frames,validAction} from './web/performance.mjs'
import {findBand} from './band.mjs'
const projects=['Crossing','After'].map(name=>read('web/'+name+'.mmp'))
const wasm=read('web/player.wasm')
const module=new WebAssembly.Module(wasm)
const x=instantiate(new WebAssembly.Module(read('web/check.wasm')))
const p=new Performance(module,projects)
console.log(process.version,process.arch,process.platform)
console.log('Live module bytes',wasm.length,'fixed linear memory',p.x.memory.buffer.byteLength,
  'check memory',x.memory.buffer.byteLength,'player struct',x.footprint())
console.log('Project bytes',projects.map(file=>file.length),'staging capacity per bank',600000)
assert(!validAction(['midi',102,144,61,97],1))
assert(!validAction(['midi',106,150,26,3],1))
assert(!validAction(['command',0,1],0))
const actions=[
  ['attach',0],['attach',1],['slot',2,-1],['slot',10,-1],
  ['midi',101,144,60,101],['midi',104,144,48,103],['midi',101,153,36,99],
  ['midi',102,144,64,88],['command',3,1],
]
const q=new Performance(module,projects)
for(const op of actions)for(const e of [p,q])assert.equal(e.apply(op),'')
const durations=[]
let bytes=0,nonzero=0,max=0
for(let i=1;i<=1500;i++){
  const t=performance.now()
  const pcm=p.block(),hash=fingerprint(pcm)
  durations.push(performance.now()-t)
  if(hash)nonzero++
  for(const sample of pcm)max=Math.max(max,Math.abs(sample))
  assert.deepEqual(pcm,q.block())
  bytes+=JSON.stringify({type:'tick',block:i,hash}).length
}
durations.sort((a,b)=>a-b)
assert(nonzero>0)
console.log('30 s live model, kit + layered keys + P85 + transport, 2 instances exact',
  frames*1500,'stereo frames, peak',max,'nonzero blocks',nonzero)
console.log('Server render and fingerprint ms per 20 ms block, median / p95 / max',
  [750,1425,1499].map(i=>durations[i].toFixed(3)).join(' / '))
console.log('Tick JSON bytes per second per seat, no WS framing',Math.ceil(bytes/30))
const room=findBand(new Map(),'7'.repeat(32))
try{
  const owner=room.join('A',()=>{},()=>{})
  const guest=room.join('B',()=>{},()=>{})
  assert.equal(room.engine.tickets.size,6)
  const lost=room.engine.tickets.get(104)
  room.handle(guest,{type:'action',epoch:room.epoch,op:['midi',104,144,67,86]})
  guest.seen-=15000
  room.pulse()
  assert.equal(room.engine.tickets.size,3)
  const back=room.join('B',()=>{},()=>{})
  assert.notEqual(room.engine.tickets.get(104),lost)
  assert(!room.engine.x.midi(104,lost,144,61,96))
  while(room.log.length<16000)
    room.handle(owner,{type:'action',epoch:room.epoch,op:['midi',101,176,74,89]})
  assert(room.engine.x.state(4))
  console.log('Timeout, rebind, stale ticket rejection and journal cap Panic passed. Example JSON bytes',JSON.stringify(room.log).length)
  room.handle(owner,{type:'action',epoch:room.epoch,op:['project',1]})
  assert.equal(room.engine.x.state(5),2)
  assert.equal(room.engine.x.state(1),0)
  assert.equal(room.engine.tickets.size,6)
  room.retire(back)
  room.retire(owner)
}finally{room.stop()}
