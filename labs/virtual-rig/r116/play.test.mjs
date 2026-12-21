import assert from 'node:assert/strict'
import {crc32} from 'node:zlib'
import StagePlayer from '../build/r116/player.js'
import {Fixture,Inspector,connectControls} from './transport.mjs'

const create=async(remote=true)=>new Fixture(await StagePlayer(),remote)
const render=(f,count)=>{
  const pcm=new Int16Array(count*96)
  for (let k=0;k<count;k+=64) pcm.set(f.render(Math.min(64,count-k)),96*k)
  return pcm
}
const crc=pcm=>crc32(Buffer.from(pcm.buffer,pcm.byteOffset,pcm.byteLength)).toString(16)
const tap=(c,n)=>{ c.input(1,[144,n,127]); c.input(1,[128,n,0]) }
const shifted=(c,n)=>{ c.input(1,[144,98,127]); tap(c,n); c.input(1,[128,98,0]) }
const pedal=(c,on)=>c.input(0,[176,64,on?127:0])
const down=c=>c.input(0,[144,62,92])
const up=c=>c.input(0,[128,62,0])

async function show(remote) {
  const f=await create(remote)
  const link=f.attach()
  assert.equal(f.read().samples,1)
  shifted(link.contacts,93)
  assert(f.read().showing)
  const take=render(f,16000+(remote?3:0))
  assert.equal(crc(take.subarray(remote?288:0)),'2e57a821')
  assert(render(f,8).every(v=>v===0))
  const {completed,hits,drops}=f.read()
  assert.deepEqual({completed,hits,drops},{completed:1,hits:109,drops:0})
  link.close()
  return {frames:768000,crc32:'2e57a821',hits,drops,alignment:remote?144:0}
}
const result={local:await show(false),alpha:await show(true)}
const f=await create(), link=f.attach(), c=link.contacts
const inspector=new Inspector(link)
const {head,strips,graph}=await inspector.poll()
assert.deepEqual(graph.boots,[301,0,517,0])
assert.equal(strips.length,8)
assert.equal(new Set(link.lamps().map(b=>b[1])).size,55)
assert.equal(strips[2].tone,74)
assert.equal(f.read().focus,2)
tap(c,91)
render(f,5)
pedal(f.apc,true); down(f.apc); pedal(c,true); down(c)
render(f,11)
up(f.apc); up(c); render(f,11)
const gates=()=>[f.read().keys,f.read().pc,f.read().keyPedal,f.read().pcPedal]
assert.deepEqual(gates(),[1,1,1,1])
// APC K1 is a relative three-unit turn. Try an older absolute edit.
f.apc.input(1,[176,48,1])
let write=await inspector.set(2,'tone',92,strips[2].revision)
assert.equal(write.status,'stale')
const reed=write.data.strips[2]
assert.equal(reed.tone,77)
write=await inspector.set(2,'tone',92,reed.revision)
assert.equal(write.status,'applied')
assert.equal(write.data.strips[2].tone,92)
assert.deepEqual(gates(),[1,1,1,1])
const bell=await inspector.set(5,'pan',119,write.data.head.revision)
assert.equal(bell.data.strips[5].pan,119)
assert.deepEqual([f.read().focus,f.read().keyRoute,f.read().pcRoute],[2,4,4])
const before=f.read()
const oldLights=link.lamps()
link.close()
inspector.close()
render(f,200)
assert.deepEqual(gates(),[1,0,1,0])
assert.deepEqual(link.lamps(),[])
assert(!up(c))
link.close() // idempotent
f.apc.input(1,[176,48,4])
const next=f.attach(), again=new Inspector(next)
const fresh=await again.poll()
assert.equal(fresh.strips[2].tone,104)
assert.notEqual(fresh.head.session,head.session)
assert.equal(fresh.head.boot,head.boot)
assert.equal(f.read().playing,1)
assert.equal(f.read().frames,before.frames+9600)
assert.equal(next.lamps().length,55)
assert.notDeepEqual(next.lamps(),oldLights)
assert.deepEqual(gates(),[1,0,1,0])
result.sustain={initial:74,turn:77,old:'stale',commit:92,rejoinTone:104,
  appliedRevision:fresh.head.revision,joined:[head.session,fresh.head.session],
  boot:head.boot,lamps:55,continuedFrames:f.read().frames-before.frames,
  gatesAndPedals:gates(),apcFocus:f.read().focus,routeMasks:[f.read().keyRoute,f.read().pcRoute]}
pedal(f.apc,false)
render(f,10)
assert.deepEqual(gates(),[0,0,0,0])
const placement=await again.place(0,fresh.graph,80)
assert.equal(placement.status,'waiting')
render(f,placement.when-f.read().block)
assert.equal(f.read().room,0)
render(f,1)
const applied=(await again.poll()).graph
assert.equal(applied.status,'applied')
assert.equal(applied.at,placement.when)
assert.equal(applied.eligible,4)
render(f,125)
assert.equal(f.read().wet,0)
render(f,32)
assert(f.read().wet>0)
result.echo={block:applied.at,revision:applied.revision,votes:applied.got,wetPeak:f.read().wet}
assert.equal((await again.place(1,fresh.graph)).status,'stale')
shifted(next.contacts,81)
assert(f.read().panic)
tap(next.contacts,93)
assert(render(f,256).every(v=>v===0))
assert(f.read().panic)
tap(next.contacts,91)
assert(!f.read().panic)
assert(render(f,64).some(v=>v!==0))
assert.equal(f.read().drops,0)
assert.equal(f.read().conflicts,0)
result.panic={silentFrames:256*48,recordBlocked:true,freshPlay:true}
next.close()
const slow=f.attach({lag:3}), late=new Inspector(slow)
const read=late.poll()
await new Promise(r=>setTimeout(r,4))
slow.close()
await assert.rejects(read,/Retired session/)
const current=f.attach()
assert.equal(current.lamps().length,55)
assert.equal(f.module.ccall('post','string',['string'],['INFO\n']),'')
// Web Serial API shape, fragmented reply from an independent WASM target.
// No physical port, monitor, audio graph or service is involved.
let controller,closed=false,drop=false
const writes=[]
const fake={
  requestPort:async({filters})=>{
    assert.deepEqual(filters,[{usbVendorId:0xcafe,usbProductId:0x4052}])
    return {
      async setSignals({dataTerminalReady}){assert(dataTerminalReady)},
      async open({baudRate}){assert.equal(baudRate,115200)},
      readable:new ReadableStream({start(c){ controller=c }}),
      writable:new WritableStream({async write(chunk){
        const line=new TextDecoder().decode(chunk)
        writes.push(line[2])
        const answer=await current.exchange(line)
        if (!drop) {
          const data=new TextEncoder().encode(answer)
          controller.enqueue(data.slice(0,12)); controller.enqueue(data.slice(12))
        }
      }}),
      async close(){closed=true}
    }
  }
}
const wire=await connectControls(fake,100)
await assert.rejects(wire.exchange('PANIC\n'),/Musical/)
const serial=new Inspector(wire)
const bank=await serial.poll()
assert.equal(bank.strips.length,8)
assert.equal((await serial.set(2,'tone',83,bank.head.revision)).status,'applied')
drop=true
await assert.rejects(serial.set(2,'tone',99,serial.data.head.revision),/reply timeout/)
await new Promise(r=>setTimeout(r,1))
assert(closed)
assert.equal(writes.filter(x=>x==='T').length,2)
current.close()
const recovered=new Inspector(f.attach())
assert.equal((await recovered.poll()).strips[2].tone,99)
result.serial={commands:writes.join(''),noRetry:true,recovered:99}
console.log(JSON.stringify(result,null,2))
