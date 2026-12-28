import test from 'node:test'
import assert from 'node:assert/strict'
import {readFile} from 'node:fs/promises'
import {standardLibrary} from '../web/files.mjs'
import {inspect, proposals, read, write} from '../web/model/index.mjs'

const library = await standardLibrary()
const profile = id => library.find(p => p.id === id)
const design = async id => read(await readFile('web/designs/' + id + '.yaml','utf8'))
const codes = d => inspect(d,library).issues.map(i => i.code)
const gp = n => 'GP' + n
function add(d, id, type, part, port, pins, bus = id) {
  d.components.push({id, profile:part, revision:profile(part).revision})
  if (!d.buses.some(b => b.id === bus)) d.buses.push({id:bus,type,controller:'main'})
  const connection = {id, bus,component:id,port,pins}
  if (part === 'lane') connection.clock = 'follower'
  d.connections.push(connection)
  return connection
}

test('PIO accepts every exposed ascending pair, keeps native first and offers each pair once', async () => {
  for (const board of ['pico','pico2']) {
    const d = await design('alternative')
    d.components[0].profile = board
    const c = d.connections[0]
    c.pins = {}
    const groups = proposals(d,library).filter(p => p.action.type === 'group')
    const pins = profile(board).wiring.pins
    for (let n=0; n<29; n++) {
      const sda = gp(n), scl = gp(n+1)
      if (!pins.includes(sda) || !pins.includes(scl)) continue
      assert.equal(groups.filter(({action:{value:v}}) => v.sda === sda && v.scl === scl).length,1)
      c.pins = {sda,scl}
      const report = inspect(d,library)
      assert.deepEqual(report.issues,[])
      assert.equal(report.routes[0].mode,n % 2 ? 'pio' : 'native')
    }
    c.pins = {sda:'GP21',scl:'GP26'}
    assert.ok(codes(d).includes('unsupported'))
  }
})

test('SDIO groups can move, including a partially specified group, but cannot span a hole', async () => {
  const d = await design('sdio')
  const c = d.connections[0]
  c.pins = {clk:'GP3'}
  const offers = proposals(d,library).filter(p => p.action.type === 'group')
  assert.equal(offers.length,1)
  Object.assign(c.pins,offers[0].action.value)
  assert.equal(c.pins.d3,'GP8')
  assert.deepEqual(codes(d),[])
  c.pins.d3 = 'GP9'
  assert.ok(codes(d).includes('unsupported'))
  c.pins.d3 = 'GP23'
  assert.ok(codes(d).includes('unavailable'))
})

test('generic PIO clocks use a pair, data can be distant, shared or on a second lane', async () => {
  const d = await design('alternative')
  const clocks = {bclk:'GP1',fs:'GP2'}
  const a = add(d,'a','tdm','lane','audio',{...clocks,data:'GP17'})
  const b = add(d,'b','tdm','lane','audio',{...clocks,data:'GP17'})
  add(d,'c','tdm','lane','audio',{...clocks,data:'GP26'},'a')
  const report = inspect(d,library)
  assert.deepEqual(report.issues,[])
  const routes = report.routes.slice(1)
  assert.equal(new Set(routes.map(r => r.clockResource)).size,1)
  assert.equal(new Set(routes.map(r => r.dataResource)).size,2)
  b.pins.fs = 'GP3'
  assert.ok(codes(d).includes('unsupported'))
  b.pins = {...clocks,data:a.pins.fs}
  assert.ok(codes(d).includes('pin-conflict'))
  b.pins = {...clocks}
  assert.ok(proposals(d,library).some(p => p.action.value === 'GP17'))
})

test('fixed Base codec and MCU lanes share only their specified pins, with separate terminal GPIO', async () => {
  for (const base of ['base','baseTwo','compact']) {
    const d = await design(base)
    const lane = add(d,'worker','tdm','lane','audio',{bclk:'GP20',fs:'GP21',data:'GP25'})
    const terminal = add(d,'panelLed','gpio','pixel','input',{data:'GP2'})
    assert.deepEqual(codes(d),[])
    terminal.pins.data = 'GP25'
    assert.ok(codes(d).includes('unavailable'))
    terminal.pins.data = 'GP2'
    lane.pins.data = 'GP22'
    assert.ok(codes(d).includes('pin-conflict'))
    lane.pins = {bclk:'GP20',fs:'GP21',data:'GP28'}
    assert.ok(codes(d).includes('unsupported'))
  }
})

test('Base switch policy isolates sibling descriptors but checks colliding height straps', async () => {
  const d = await design('base')
  const upstream = d.connections.find(c => c.id === 'audioSelect')
  const second = add(d,'another','i2c','mux','switch',{...upstream.pins},upstream.bus)
  second.address = 113
  add(d,'extraID','i2c','eeprom','descriptor',{...upstream.pins})
  d.buses.at(-1).via = {connection:second.id,channel:0}
  assert.deepEqual(codes(d),[])
  const lib = structuredClone(library)
  delete lib.find(p => p.id === 'base').wiring.oneSwitchAtATime
  assert.ok(inspect(d,lib).issues.some(i => i.code === 'address-conflict'))
  second.address = 112
  assert.ok(codes(d).includes('address-conflict'))
})

test('vendor data and stack survive YAML edits, wrong shape still fails', async () => {
  const d = await design('base')
  d.stack = {base:'base',bays:[['audio'],['ui'],[],[]],sd:true}
  d.extensions = {custom:{target:'prototype',values:[1,2,3]}}
  assert.deepEqual(read(write(d)),d)
  d.stack.bays.push([])
  assert.throws(() => write(d),/4 bays/)
})
