import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {crc32} from 'node:zlib'
import Travel from '../build/r145/travel.js'
import {Device,note,kickPads,encoder,pedal,score} from './player.mjs'
import {Client,allowed} from './client.mjs'
const read=path=>JSON.parse(readFileSync(new URL('../build/r145/in/labs/'+path+'/results.json',import.meta.url)))
const r110=read('apc-emulator/r110'),r111=read('probe-hub/r111')
assert.equal(r110.uf2_sha256,r111.alpha)
const make=async(worker=true)=>new Device(await Travel(),worker)
const client=()=>new Client(error=>assert.fail(error))
const link=(d,name='Sim')=>({name,device:d,write:(p,b)=>d.write(p,b)})
function tap(d,n) {
  for(const v of [127,0]) assert.ok(d.write(1,note(n,v)))
  d.advance(60)
}
const result={}
result.show=[]
for(const worker of [0,1]){
  const d=await make(worker)
  for(const [n,v] of [[98,127],[93,127],[93,0],[98,0]]) assert.ok(d.write(1,note(n,v)))
  d.advance(16001)
  const s=d.state()
  assert.equal(s.crc.toString(16),r110.restart[worker].band.crc)
  assert.equal(s.crc.toString(16),r111.restarts[worker].band.crc)
  assert.equal(s.flash,109)
  result.show.push(s.crc.toString(16))
}
const walk=await make()
tap(walk,98)
tap(walk,37)
result.kick=kickPads.map(n=>{
  walk.clearMeter()
  tap(walk,n)
  walk.advance(340)
  return walk.state().peak
})
assert.deepEqual(result.kick,r110.kick_peaks)
assert.deepEqual(result.kick,r111.controls.kick)
tap(walk,98)
tap(walk,32)
result.k8=[1,-1].map((delta,i)=>{
  walk.write(1,encoder(delta))
  walk.advance(50)
  const v=walk.state().published
  assert.equal(v,r110.controls[i].master)
  assert.equal(v,r111.controls.master_slot[i].master)
  return v
})

// Same browser, distinct renderers, identical timestamped taps.
const local=await make(),alpha=await make(),c=client()
let first
for(const [d,label] of [[local,'Local'],[alpha,'Sim']]){
  c.join(link(d,label))
  const before=c.log.length
  assert.ok(c.phrase(0))
  const audio=[]
  for(let ms=0;ms<3200;ms++){
    c.advance(ms)
    d.advance(1,pcm=>audio.push(Buffer.from(pcm.slice().buffer)))
  }
  assert.deepEqual(c.log.slice(before).map(([,p,...bytes])=>[p,bytes]),score().map(([,p,b])=>[p,b]))
  const s=d.state()
  assert.equal(s.attacks,4)
  assert.ok(s.nz>0 && !s.drops && !s.held && !s.page)
  assert.equal(c.leave(),0)
  const buf=Buffer.concat(audio)
  if(first) assert.ok(buf.equals(first))
  else first=buf
  result[label]={packets:score().length,peak:s.peak,nz:s.nz,stereo:crc32(buf).toString(16)}
}
alpha.toggleBand()
alpha.advance(700)
const before=alpha.state()
assert.ok(before.playing)
c.join(link(alpha))
c.chord()
alpha.advance(30)
const hold=alpha.state()
assert.deepEqual([hold.down,hold.held,hold.pedal],[0,3,1])
// Switch with a pedal and one physical contact still down.
assert.ok(c.send(0,note(72,90)))
alpha.advance(1)
c.leave()
assert.deepEqual(c.log.slice(-2),[['Sim',0,128,72,0],['Sim',0,176,64,0]])
c.join(link(local,'Local'))
alpha.advance(1400)
const left=alpha.state()
assert.deepEqual([left.down,left.held,left.pedal],[0,0,0])
assert.ok(left.playing && left.position>before.position && left.clips>before.clips)
assert.equal(left.run,before.run)
assert.equal(left.route,before.route)
c.leave()
c.join(link(alpha))
assert.equal(alpha.state().attacks,left.attacks)
assert.ok(c.send(0,note(62,90)))
assert.ok(!c.send(0,note(62,90)))
alpha.advance(10)
assert.equal(alpha.state().attacks,left.attacks+1)
c.release()
alpha.advance(25)
result.join={run:left.run,positions:[before.position,hold.position,left.position],held:[hold.held,left.held],clips:[before.clips,left.clips],session:left.session,rejoinAttacks:1}

// An actual origin has priority over PC on each of the two shared ports.
const draft=c.draft(alpha.state(),1)
alpha.write(1,encoder(1),true)
alpha.advance(32)
const n=c.log.length
assert.equal(c.apply(draft),false)
assert.equal(c.log.length,n)
assert.ok(c.send(1,encoder(-1))) // FIFO accepted, player rejects the owner
alpha.advance(32)
assert.equal(alpha.state().master,86)
assert.equal(alpha.state().conflicts,1)
alpha.detach(true)
alpha.advance(1)
assert.ok(c.apply(c.draft(alpha.state(),-1)))
alpha.advance(32)
assert.equal(alpha.state().published,83)
result.edit={staleWrites:0,conflicts:1,master:[83,86,83]}
c.chord()
alpha.advance(2)
alpha.write(0,note(62,88),true)
alpha.advance(2)
assert.equal(alpha.state().held,1)
c.leave()
alpha.advance(10)
assert.equal(alpha.state().held,1)
alpha.write(0,note(62,0),true)
alpha.advance(3)
assert.equal(alpha.state().held,0)
alpha.detach(true)
alpha.advance(1)
assert.equal(alpha.state().route,before.route)
result.takeover={heldDuringApc:[1,1,0],conflicts:alpha.state().conflicts}

// Missing final edge is a real limitation. Web MIDI close is not USB detach.
const lost=client()
lost.join(link(alpha))
lost.chord()
alpha.advance(1000)
assert.equal(alpha.state().held,3)
const old=alpha.state().session
alpha.detach()
alpha.advance(3)
assert.equal(alpha.state().held,0)
assert.notEqual(alpha.state().session,old)
assert.equal(alpha.state().run,before.run)
result.lostCleanup={heldAfter1s:3,heldAfterUsbDetach:0}
for(const bytes of [[144,81,127],[144,91,127],[144,93,127],[144,30,127],[176,119,1],[176,123,0],[240,1,247]])
  for(const port of [0,1]) assert.equal(allowed(port,bytes),false)
const panic=await make()
for(const n of [98,81])panic.write(1,note(n,127))
panic.advance(1)
for(const n of [81,98])panic.write(1,note(n,0))
panic.advance(1)
assert.equal(panic.state().panic,1)
c.join(link(panic))
c.chord()
c.leave()
panic.advance(100)
assert.ok(panic.state().panic && !panic.state().nz)
result.panicLocked=true
console.log(JSON.stringify(result,null,2))
