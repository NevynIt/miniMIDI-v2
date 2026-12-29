import {loadBoard} from '../web/inventory/index.mjs'
import test from 'node:test'
import assert from 'node:assert/strict'
import {readFile} from 'node:fs/promises'
import {readDesign, writeDesign, standardLibrary} from '../web/files.mjs'
import {buildStack, expansionNames} from '../web/stack.mjs'
import {read, write, wireState, edit, addGroup, extractGroup, instantiate} from '../web/model/index.mjs'
import {recordVerification} from '../web/model/assembly.mjs'
import {firmwareInput, portableDesign, packedBoard} from '../web/model/hardware.mjs'

const library = await standardLibrary()
const load = async name => read(await readFile('web/designs/'+name+'.yaml','utf8'))
const reopen = async d => readDesign(await writeDesign(d))
function installed(d) {
  assert.equal(d.assembly.length,d.connections.reduce((n,c) => n + Object.keys(c.pins).length,0))
  for (const w of d.assembly) {
    assert.ok(w.factory && w.connected,w.connection+'.'+w.signal)
    assert.equal(w.verification,'unverified')
  }
}

test('standard profiles agree with every reference path, including pre-recipe examples', async () => {
  for (const name of ['base','baseTwo','compact','discovery','twin-stack','compute']) installed(await load(name))
  for (const base of ['base','baseTwo','compact'])
    for (const type of Object.keys(expansionNames))
      installed(buildStack({base,bays:[[type]]},library).design)
})

test('dual Compute preserves 61 installed signals through portable firmware handoff', async () => {
  const d = await load('compute-pair')
  assert.equal(d.connections.length,25)
  assert.equal(d.assembly.length,61)
  installed(d)
  const boards = {}
  for (const type of ["baseTwo","ui","codec","compute","led"]) boards[type] = packedBoard(await loadBoard(type))
  const saved = await reopen(portableDesign(d,library,boards))
  installed(firmwareInput(saved).design)
  recordVerification(d,'storage-card','cs','failed')
  const state = wireState(await reopen(d),'storage-card','cs')
  assert.ok(state.connected && state.factory)
  assert.equal(state.verification,'failed')
  assert.throws(() => recordVerification(d,'storage-card','cs','yes'))
})

test('a custom extension and a changed factory pin require only the new wiring', async () => {
  const d = await load('compute-pair')
  d.components.push({id:'extra',profile:'oled',revision:1})
  d.connections.push({id:'external',bus:'root',component:'extra',port:'display',pins:{sda:'GP28',scl:'GP29'}})
  const pin = {connection:'storage-card',signal:'cs'}
  recordVerification(d,pin.connection,pin.signal,'verified')
  const unlocked = edit(d,{type:'lock',...pin,value:false})
  const moved = await reopen(edit(unlocked,{type:'pin',...pin,value:'GP1'}))
  assert.equal(moved.assembly.filter(w => w.factory).length,60)
  assert.equal(wireState(moved,'storage-card','cs').verification,'unverified')
  assert.equal(wireState(moved,'storage-card','cs').connected,false)
  assert.equal(wireState(moved,'external','sda').connected,false)
  assert.equal(wireState(moved,'external','scl').connected,false)
  installed(edit({...moved,connections:moved.connections.slice(0,-1)},{type:'pin',...pin,value:'GP17'}))
})

test('mux address, channel, peer pin and clock edits retire saved checks', () => {
  for (const [id,signal,change] of [
    ['bay1h1-processing-descriptor','sda',d => d.connections.find(c => c.port==='switch' && c.address).address++],
    ['bay1h1-processing-descriptor','sda',d => d.buses.find(b => b.id==='bay1').via.channel++],
    ['bay1h1-processing-lane0','data',(d,c) => c.peerPins.data='GP11'],
    ['bay1h1-processing-lane0','bclk',(d,c) => c.clock='driver'],
  ]) {
    const {design:d} = buildStack({base:'base',bays:[['processing']]},library)
    recordVerification(d,id,signal,'verified')
    change(d,d.connections.find(c => c.id===id))
    const next = read(write(d))
    assert.deepEqual(wireState(next,id,signal),{connected:false,colour:'',verification:'unverified'})
  }
})

test('Pico stays manual even with a forged factory flag, edits cannot resurrect old evidence', async () => {
  const pin = {connection:'displayLink',signal:'sda'}
  const d = await load('pico-display')
  const checked = await reopen(edit(d,{type:'progress',...pin,value:{connected:true}}))
  assert.ok(wireState(checked,'displayLink','sda').connected)
  assert.ok(!wireState(checked,'displayLink','scl').connected)
  recordVerification(checked,'displayLink','sda','verified')
  const moved = edit(checked,{type:'pin',...pin,value:'GP2'})
  const back = edit(moved,{type:'pin',...pin,value:'GP6'})
  assert.deepEqual(wireState(back,'displayLink','sda'),{connected:false,verification:'unverified',colour:''})
  checked.assembly[0].factory = true
  assert.ok(!wireState(await reopen(checked),'displayLink','sda').connected)
})

test('export and copy retain factory paths after renaming, reset manual marks and tests', async () => {
  const d = await load('compute-pair')
  recordVerification(d,'storage-card','cs','verified')
  const grouped = addGroup(d,{id:'unit',name:'Unit',groups:d.groups.map(g => g.id),ports:[],
    components:['main','storage','bays']})
  const source = await reopen(extractGroup(grouped,'unit'))
  const target = await load('pico-display')
  const copy = await reopen(instantiate(target,source,'unit','kit'))
  assert.equal(copy.assembly.filter(w => w.factory).length,61)
  assert.ok(copy.assembly.every(w => w.connected && w.verification==='unverified'))
  assert.ok(!wireState(copy,'displayLink','sda').connected)
  copy.connections.find(c => c.id==='kit-storage-card').pins.cs='GP2'
  assert.ok(!wireState(await reopen(copy),'kit-storage-card','cs').connected)
})

test('private saved stack survives offline round trip', {skip:!process.env.HARDWARE_REPLAY}, async () => {
  // Avoid printing private paths, endpoints or YAML in a failing test report.
  try {
    const d = await readDesign(new Blob([await readFile(process.env.HARDWARE_REPLAY)]))
    installed(d)
    const saved = await reopen(d)
    assert.deepEqual(saved,d)
    const input = firmwareInput(saved)
    installed(input.design)
    assert.equal(input.requiresReview,false)
  } catch {
    assert.fail('Private hardware replay failed')
  }
})
