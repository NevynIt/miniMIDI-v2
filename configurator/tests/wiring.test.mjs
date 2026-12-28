import test from 'node:test'
import assert from 'node:assert/strict'
import {readFile} from 'node:fs/promises'
import {standardLibrary} from '../web/files.mjs'
import {read,write,inspect,options,edit,proposals,describe} from '../web/model/index.mjs'

const file = async name => read(await readFile('web/examples/'+name+'.yaml','utf8'))
const profiles = [...await standardLibrary(), await file('peer'), await file('host')]
const conflict = await file('conflict')
const unlocked = edit(conflict,{type:'lock',connection:'reader',signal:'cs',value:false})
const repaired = edit(unlocked,{type:'pin',connection:'reader',signal:'cs',value:'GP5'})
const codes = d => inspect(d,profiles).issues.map(i => i.code)

test('GP6 conflict remains until accepted, lock survives round trip', () => {
  const d = read(write(conflict))
  assert.deepEqual(options(d,profiles,'reader').locked,['cs'])
  assert.match(describe(inspect(d,profiles).issues[0]),/GP6.*screen.display.SDA.*storage.card.CS/)
  assert.ok(proposals(d,profiles).every(p=>p.action.connection==='screenLink'))
  assert.deepEqual(proposals(edit(d,{type:'lock',connection:'screenLink',signal:'sda',value:true}),profiles),[])
  const plan = proposals(unlocked,profiles).find(p=>p.action.value==='GP5')
  assert.equal(plan.action.value,'GP5')
  assert.throws(() => edit(d,plan.action),/unlocked/)
  assert.deepEqual(edit(unlocked,plan.action),repaired)
  assert.deepEqual(codes(read(write(repaired))),[])
  assert.equal(unlocked.connections[1].pins.cs,'GP6')
  const lib = structuredClone(profiles)
  lib[0].wiring.reserved.push('GP5')
  assert.ok(!proposals(unlocked,lib).some(p => p.action.value === 'GP5'))
  assert.ok(inspect(repaired,lib).fixed.includes('main reserves GP5'))
})

test('shared bus checks actual pins, visible addresses and method', () => {
  const d = structuredClone(repaired)
  d.components.push({id:'extra',profile:'oled',revision:1})
  d.connections.push({...structuredClone(d.connections[0]),component:'extra',id:'other'})
  assert.deepEqual(codes(d),['address-conflict'])
  const lib = structuredClone(profiles)
  lib.push({...lib[2],id:'alternate',ports:[{...lib[2].ports[0],address:{choices:[60,61],method:'Bridge'}}]})
  d.components.at(-1).profile = 'alternate'
  const proposal = proposals(d,lib)[0]
  assert.match(proposal.message,/Bridge/)
  assert.equal(proposal.action.value,61)
  assert.equal(inspect(edit(d,proposal.action),lib).incomplete,false)
  d.components.at(-1).profile = 'oled'
  d.connections.at(-1).pins.sda = 'GP10'
  assert.ok(codes(d).includes('split-bus'))
  d.connections.at(-1).pins.sda = 'GP6'
  d.connections.at(-1).bus = 'isolated'
  d.buses.push({id:'isolated',controller:'second',type:'i2c'})
  d.components.push({id:'second',profile:'pico2',revision:1})
  assert.deepEqual(codes(d),[])
})

test('whole group needs one controller or explicit PIO tuple', () => {
  const d = edit(repaired,{type:'pin',connection:'screenLink',signal:'sda',value:'GP10'})
  const lib = structuredClone(profiles)
  assert.equal(inspect(d,lib).routes[0].mode,'native')
  d.connections[0].pins.sda = 'GP8'
  assert.equal(inspect(d,lib).routes[0].mode,'unsupported')
  lib[0].wiring.routes.push({id:'custom',bus:'i2c',mode:'pio',resource:'soft',pins:{sda:'GP8',scl:'GP7'}})
  const report = inspect(d,lib)
  assert.equal(report.routes[0].mode,'pio')
  assert.ok(report.deferred.some(s => s.includes('PIO')))
  assert.equal(inspect(repaired,lib).routes[0].mode,'native')
  assert.ok(codes(edit(d,{type:'pin',connection:'screenLink',signal:'scl',value:null})).includes('missing-signal'))
})

test('TDM follows primary and validates peer pins, virtual has no GPIO', async () => {
  const d = await file('tdm')
  assert.deepEqual(codes(d),[])
  d.connections[0].clock = 'driver'
  assert.deepEqual(codes(d),['clock'])
  d.connections[0].peerPins.data = 'GP12'
  assert.ok(codes(d).includes('unsupported'))
  assert.deepEqual(codes(await file('virtual')),[])
})

test('custom profile names and DAC coexist with repaired wiring', () => {
  const d = structuredClone(repaired)
  d.components.push({id:'sound',profile:'dac',revision:1})
  d.buses.push({id:'play',controller:'main',type:'i2s'})
  d.connections.push({id:'output',component:'sound',port:'playback',bus:'play',pins:{bclk:'GP10',lrclk:'GP11',din:'GP12'}})
  const lib = structuredClone(profiles)
  lib[0].id = d.components[0].profile = 'customBoard'
  lib[0].name = 'Custom board ✨'
  assert.deepEqual(inspect(read(write(d)),lib).issues,[])
})

test('empty group can be filled explicitly and existing pins survive', () => {
  const d = structuredClone(repaired)
  d.connections[0].pins = {}
  const plan = proposals(d,profiles).find(p => p.action.type === 'group')
  assert.deepEqual(edit(d,plan.action),repaired)
  assert.deepEqual(d.connections[0].pins,{})
  assert.throws(() => edit(repaired,plan.action),/open signal/)
})
