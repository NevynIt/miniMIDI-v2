import test from 'node:test'
import assert from 'node:assert/strict'
import {standardLibrary} from '../web/files.mjs'
import {inspect, read, write} from '../web/model/index.mjs'
import {buildStack, expansionNames} from '../web/stack.mjs'

const profiles = await standardLibrary()
const generate = (base, bays, sd = true) => {
  const {design} = buildStack({base, bays, sd}, profiles)
  const report = inspect(design, profiles)
  assert.deepEqual(report.issues, [])
  assert.deepEqual(report.warnings, [])
  assert.deepEqual(read(write(design)), design)
  assert.deepEqual(buildStack(design.stack, profiles).design, design)
  return design
}

test('Two-slot example wires processing and UI beside audio and LED', () => {
  const d = generate('baseTwo', [['processing','ui'],['audio','led']])
  assert.deepEqual(d.connections.filter(c => c.address).map(c => c.address), [112,113,112,113])
  assert.deepEqual(d.connections.filter(c => c.clock).map(c => c.pins.data), ['GP24','GP25','GP26','GP27'])
  assert.deepEqual(d.connections.find(c => c.pins.dout).pins, {bclk:'GP20', fs:'GP21', din:'GP22', dout:'GP23'})
  assert.deepEqual(d.connections.find(c => c.port === 'input').pins, {data:'GP6'})
  assert.equal(d.connections.find(c => c.port === 'card').pins.cs, 'GP17')
  assert.equal(d.groups.length, 4)
  assert.equal(d.locks.length, d.connections.reduce((sum,c) => sum + Object.keys(c.pins).length, 0))
})

test('All expansion choices fit each Base separately and survive YAML', () => {
  for (const base of ['base', 'baseTwo', 'compact']) {
    generate(base, [], false)
    for (const kind of Object.keys(expansionNames)) generate(base, [[kind]])
  }
})

test('Compact faces and silent spacers use the correct bus and height', () => {
  const d = generate('compact', [['spacer','audio','spacer','ui'],['cv','led']], false)
  const modules = d.connections.filter(c => c.address)
  assert.deepEqual(modules.map(c => c.address), [113,119,112,113])
  assert.deepEqual(modules.map(c => c.pins.sda), ['GP4','GP4','GP10','GP10'])
  assert.equal(d.components.some(c => ['rootMux','sd'].includes(c.profile)), false)
})

test('All sixteen positions and independent branches share the Base clock', () => {
  const d = generate('base', [
    ['compute','processing','audio','led'], ['audio','audio','audio','ui'],
    ['trs','cv','wireless','led'], ['spacer','spacer','processing','led'],
  ])
  assert.equal(d.groups.length, 14)
  assert.deepEqual(d.connections.filter(c => c.port === 'input').map(c => c.pins.data),
    ['GP2','GP10','GP14'])
  assert.equal(d.connections.filter(c => c.pins.data === 'GP24').length, 6)
  assert.equal(d.connections.filter(c => c.pins.dout === 'GP23').length, 4)
  assert.deepEqual(d.buses.filter(b => b.via?.connection === 'bays-switch').map(b => b.via.channel), [0,1,2,3])
})

test('No silent truncation or substitution of unavailable parts', () => {
  const compose = bays => buildStack({base:'compact', bays}, profiles)
  assert.throws(() => compose([[],[],[]]), /number of bays/)
  for (const part of ['ui','led']) assert.throws(() => compose([[part,'audio']]), /outermost/)
  assert.throws(() => compose([Array(5).fill('spacer')]), /four positions/)
  assert.throws(() => compose([['unknown']]), /expansion/)
  assert.throws(() => buildStack({base:'base', bays:[['audio']]}, profiles.filter(p => p.id !== 'codec')), /codec profile/)
})
