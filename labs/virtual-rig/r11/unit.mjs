import assert from 'node:assert/strict'
import {Room} from './room.mjs'
import {Synth} from './web/session.mjs'
import {bindWebMIDI,virtualAPC} from './web/midi.mjs'
import {gesture,isReturn} from './web/protocol.mjs'
import {readFileSync} from 'node:fs'

const on=[144,60,96],off=[128,60,0]
let ms=100
function rig() {
  const room=new Room(()=>ms,false)
  const advance=delta=>{ms+=delta;room.schedule()}
  const join=role=>{
    const incoming=[]
    const peer=room.join(role,m=>incoming.push(m),()=>{})
    function handle(m){room.handle(peer,m)}
    return {peer,incoming,handle,
      send:(bytes,due=ms)=>handle({type:'send',epoch:room.epoch,id:peer.id+1,events:[{bytes,due}]}),
      frames:()=>incoming.filter(m=>m.type==='midi'),
      ack:(m,reply=null)=>handle({type:'ack',seq:m.seq,epoch:m.epoch,reply,received:ms})}
  }
  return {room,advance,join,c:join('controller'),q:join('sequencer'),s:join('synth')}
}
{
  const {room,c,q,s,join}=rig()
  assert(!join('probe').peer)
  assert(!join('synth').peer)
  const other=join('controller')
  q.handle({type:'edit',cable:'play>capture',enabled:true,revision:0})
  c.handle({type:'edit',cable:'keys>voices',enabled:true,revision:0})
  assert.equal(room.revision,1)
  c.send(on)
  q.ack(q.frames()[0],on)
  q.ack(q.frames()[0],on)
  assert.equal(q.frames().length,1)
  assert.equal(room.trace.filter(e=>e.kind==='loop blocked').length,1)
  assert.equal(s.frames().length,1)
  s.ack(s.frames()[0],[150,0,21])
  assert.deepEqual(c.frames()[0].bytes,[150,0,21])
  assert.deepEqual(other.frames()[0].bytes,[150,0,21])
  assert.equal(c.frames()[0].seq,other.frames()[0].seq)
  assert.deepEqual(c.frames()[0].via,[c.peer.gen,q.peer.gen,s.peer.gen])
  c.ack(c.frames()[0],on)
  assert.equal(q.frames().length,1)
  assert.equal(room.pending.length,0)
}
{
  const {room,c,q,s,advance,join}=rig()
  c.handle({type:'delay',ms:35})
  c.send(on,ms+5)
  advance(5)
  assert.equal(q.frames().length,0)
  c.handle({type:'delay',ms:0})
  c.send(off)
  advance(34)
  assert.equal(q.frames().length,0)
  advance(1)
  assert.deepEqual(q.frames().map(m=>m.bytes),[on,off])
  const prior=q.frames()[0]
  room.retire(c.peer)
  q.ack(prior,on)
  assert.equal(s.frames().length,0)
  const next=join('controller')
  c.send(on)
  assert.equal(q.frames().length,2)
  next.send(on,ms+50)
  room.retire(q.peer)
  const newQ=join('sequencer')
  advance(51)
  assert.equal(newQ.frames().length,0)
  next.send(on)
  assert.equal(newQ.frames().length,1)
  next.send(off,ms+50)
  next.handle({type:'panic',paused:true})
  next.send(on)
  next.handle({type:'panic',paused:false})
  advance(99)
  assert.equal(newQ.frames().length,1)
  advance(8001)
  room.pulse()
  assert.equal(room.peers.size,0)
}
{
  const {room,c,q,s,advance,join}=rig()
  for (const bad of [[144,60,128],[150,0,21],[191,7,90],[0xf0,60,0xf7],[176,64,127],null,{},'monitor'])
    c.send(bad)
  c.send(on,ms+31000)
  c.handle({type:'send',id:33,epoch:0,events:[{bytes:on,due:ms,via:[]}]})
  c.handle({type:'edit',cable:'panel>probe',revision:0,enabled:true})
  s.send(on)
  assert.equal(q.frames().length,0)
  assert.equal(room.revision,0)
  c.send(on)
  c.handle({type:'send',id:c.peer.id,epoch:0,events:[{bytes:on,due:ms}]})
  assert.equal(q.frames().length,1)
  q.ack(q.frames()[0],[144,61,96])
  assert.equal(s.frames().length,0)
  const batch=Array.from({length:256},()=>({bytes:on,due:ms+5}))
  for (let i=0;i<3;i++) c.handle({type:'send',events:batch,id:c.peer.id+1,epoch:0})
  assert.equal(room.pending.length,512)
  assert.equal(c.incoming.at(-1).reason,'Queue full')
  advance(6)
  assert.equal(q.peer.inflight.size,128)
  assert.equal(room.trace.filter(e=>e.kind==='sink full').length,384)
  const live=join('controller')
  assert(join('controller').peer)
  assert(join('controller').peer)
  assert(!join('controller').peer)
  live.send([176,7,99])
  assert.equal(s.frames().length,1)
  room.retire(live.peer)
  s.ack(s.frames()[0],[191,7,99])
  assert.equal(room.level,99)
  assert.equal(room.version,1)
  s.ack(s.frames()[0],[191,7,99])
  assert.equal(room.version,1)
}
{
  const {room,c,s,join}=rig()
  const b=join('controller'), synth=new Synth()
  const input=(p,bytes)=>p.send(bytes)
  input(c,[176,7,126])
  input(b,[176,48,127])
  input(c,[176,48,125])
  assert.equal(room.level,60)
  for (const m of s.frames()) s.ack(m,synth.midi(m))
  assert.equal(room.version,3)
  assert.equal(room.level,96)
  assert.equal(c.incoming.filter(m=>m.type==='state').at(-1).level,96)
  assert.equal(b.incoming.filter(m=>m.type==='state').at(-1).level,96)
  const wave=new Float32Array(512)
  synth.midi({to:'voices',via:[1],bytes:on},0)
  synth.render(wave,100)
  const loud=Math.max(...wave)
  synth.midi({to:'gain',bytes:[176,7,48]})
  synth.render(wave,100)
  assert(loud>0)
  assert.equal(Math.max(...wave),loud/2)
  synth.midi({to:'voices',via:[2],bytes:on},0)
  synth.update({peers:[{gen:2}],epoch:1,level:48})
  assert.deepEqual(synth.voices.map(v=>v.via),[[2]])
  synth.midi({to:'voices',via:[2],bytes:[144,60,0]})
  synth.render(wave,100)
  assert(wave.every(n=>n===0))
  s.ack(s.frames()[0],[191,7,88])
  assert.equal(room.level,96)
  c.send([176,7,77])
  s.ack(s.frames().at(-1),[191,7,70])
  assert(!room.peers.has(s.peer))
  assert.equal(room.level,96)
}
{
  const apc=new EventTarget()
  const written=[],incoming=[],changes=[],echo=[]
  Object.assign(apc,{ports:{feedback:1},clearLeds(){},releaseAll(){},
    receive:(port,bytes)=>written.push({port,bytes})})
  const controller=virtualAPC(apc,n=>written.push({applied:n}))
  controller.reflect(true)
  const link=bindWebMIDI(controller.access,controller.ids,{
    input:e=>incoming.push(e),reflection:e=>echo.push(e),attach:()=>changes.push(true),
    detach:()=>changes.push(false),error:r=>assert.fail(r)})
  await new Promise(resolve=>setImmediate(resolve))
  const previous=controller.access.inputs.get(controller.ids.key)
  const {events}=JSON.parse(readFileSync('fixtures/gestures.json'))
  for (const event of events) controller.input(event.portId===1,event.bytes)
  assert.deepEqual(incoming.map(m=>m.bytes),[on,off,[144,60,127],off,[176,48,1],[176,48,127]])
  assert(incoming.every(m=>Math.abs(m.due-Date.now())<1000))
  const n=incoming.length
  assert(!link.write(on))
  link.write([150,0,21])
  link.write([191,7,78])
  assert.deepEqual(written,[{port:1,bytes:[150,0,21]},{applied:78}])
  assert.equal(echo.length,2)
  assert.equal(incoming.length,n)
  controller.plug(false)
  assert(!link.write([150,0,0]))
  controller.plug(true)
  await new Promise(resolve=>setImmediate(resolve))
  const old=new Event('midimessage')
  old.data=new Uint8Array(on)
  previous.dispatchEvent(old)
  assert.equal(incoming.length,n)
  controller.input(false,[130,60,19])
  assert.deepEqual(incoming.at(-1).bytes,[130,60,19])
  assert.deepEqual(changes,[true,false,true])
  link.close()
  assert.deepEqual(changes,[true,false,true,false])
  for (const b of [[0x96,39,127],[0xbf,7,1]]) {
    assert(isReturn(b))
    assert(!gesture(false,b))
    assert(!gesture(true,b))
  }
}
console.log('Routing, capacity, retirement, application, returns and Web MIDI port tests passed')
