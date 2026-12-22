import assert from 'node:assert/strict'
import {requestPorts,connectMidi,lamps,LampReader} from './midi.mjs'

const wire = [], lights = []
class Port extends EventTarget {
  constructor(id,type='output') {
    super()
    Object.assign(this,{id,type,state:'connected'})
  }
  async open() { this.opened=true }
  async close() { this.opened=false }
  send(bytes) { assert(this.opened); wire.push([this.id,...bytes]) }
  reply(...data) { this.dispatchEvent(Object.assign(new Event('midimessage'),{data})) }
}
const keys = new Port(2), panel = new Port(1), returns = new Port(1,'input')
let failed = -1
const options = {keys,panel,returns,onLamp:data=>lights.push(data),onLoss:lost=>failed=lost}
assert.throws(()=>requestPorts({}),/Web MIDI/)
await assert.rejects(requestPorts({requestMIDIAccess:async options=>{
  assert.deepEqual(options,{sysex:false})
  throw Error('denied')
}}), /denied/)
await assert.rejects(connectMidi({...options,panel:keys}), /separate/)
const {contacts,close} = await connectMidi(options)
assert.deepEqual(wire,[])
for (const packet of [[0xf0,0,0],[0xff,62,1],[144,62,128],[144,1,-1],[176,123,0],[176,7,127],[144,2,1,1]])
  assert(!contacts.input(0,packet))
assert(!contacts.input(1,[144,119,1]))
assert(contacts.input(0,[176,64,127]))
assert(contacts.input(0,[144,62,92]))
assert(!contacts.input(0,[144,62,92]))
assert(contacts.input(1,[144,16,127]))
assert(contacts.input(1,[176,48,127]))
assert.equal(lights.length,0)
for (const n of lamps) returns.reply(150,n,21)
returns.reply(144,98,1)
returns.reply(128,0,1)
assert.equal(lights.length,55)
assert.equal(close(),0)
assert.deepEqual(wire,[[2,176,64,127],[2,144,62,92],[1,144,16,127],[1,176,48,127],
                       [2,128,62,0],[1,128,16,0],[2,176,64,0]])
returns.reply(150,0,21)
assert.equal(lights.length,55)
assert(!contacts.input(0,[144,62,92]))
const next = await connectMidi(options)
assert(!next.contacts.input(0,[128,62,0]))
next.contacts.input(0,[144,62,92])
next.contacts.input(1,[144,17,127])
keys.state = 'disconnected'
keys.dispatchEvent(new Event('statechange'))
assert.equal(failed,1)
assert.deepEqual(wire.at(-1),[1,128,17,0])
assert(!panel.opened && !returns.opened && !keys.opened)
console.log('R116 synthetic MIDI ports passed. 55 lamp returns, no optimistic light, scoped cleanup, one missing key release reported.')

const commands=[],painted=[]
let timedOut=0
const scan=new LampReader(b=>commands.push(b),b=>painted.push(b),()=>++timedOut,126)
scan.poll(0)
assert.deepEqual(commands[0],[176,119,127])
scan.receive([176,119,10],1)
for (const n of lamps) scan.receive([150,n,5],2)
assert.equal(painted.length,0)
scan.receive(commands[0],3)
for (const n of lamps.slice(1)) scan.receive([150,n,5],4)
assert.equal(painted.length,0)
scan.poll(351)
assert.equal(timedOut,1)
assert.deepEqual(commands[1],[176,119,1])
scan.receive(commands[0],360)
scan.receive([150,0,1],361)
assert.equal(painted.length,0)
scan.receive(commands[1],362)
for (const n of lamps) scan.receive([150,n,21],363)
assert.equal(painted.length,55)
scan.poll(410)
assert.equal(commands.length,2)
scan.poll(450)
scan.receive(commands[2],451)
scan.receive([150,0,1],452)
for (const n of lamps) scan.receive([150,n,21],453)
assert.equal(painted.length,55)
console.log('R116 optional Panel CC119 passed. Tag wrap, partial, duplicate, old frame and timeout checked.')
