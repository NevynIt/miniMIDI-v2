import test from 'node:test'
import assert from 'node:assert/strict'
import {read,write,inspect,edit,proposals,reconcile,instantiate} from '../web/model/index.mjs'

// Synthetic subset for route checks independent of catalogue revisions.
const profile = (id,ports) => ({kind:'hardware-profile',version:1,id,name:id,
  revision:1,source:'Test fixture',type:'peripheral',ports})
const device = fixed => ({id:'control',bus:'i2c',role:'device',address:{fixed}})
const sd = {clk:'A',cmd:'B',d0:'C',d1:'D',d2:'E',d3:'F'}
const audio = {bclk:'G',fs:'H',din:'I',dout:'J'}
const pair = {sda:'GP6',scl:'GP7'}
const controller = (id,sda,scl) => ({id,bus:'i2c',role:'controller',native:{sda,scl}})
const board = {...profile('pico',[
  controller('i2c0',['GP0','GP4'],['GP1','GP5']),
  controller('i2c1',['GP6','GP10'],['GP7','GP11'])
]), type:'board',wiring:{
  pins:['GP0','GP1','GP4','GP5','GP6','GP7','GP10','GP11',...Object.values(sd),...Object.values(audio)],
  reserved:[],routes:[
    {id:'card',bus:'sdio',mode:'pio',resource:'cardIO',pins:sd},
    {id:'audio',bus:'tdm',mode:'pio',resource:'audioIO',pins:audio}
  ]}}
const profiles = [board,profile('switch',[{...device(112),channels:2}]),profile('display',[device(60)]),
  profile('card',[{id:'slot',role:'device',bus:'sdio',signals:Object.keys(sd)}]),
  profile('codec',[device(24),{id:'sound',role:'codec',bus:'tdm',signals:Object.keys(audio)}])]
const component = (id,profile) => ({id,profile,revision:1})
const bus = (id,type='i2c') => ({id,type,controller:'main'})
const branch = (id,connection,channel) => ({...bus(id),via:{connection,channel}})
const link = (id,bus,pins=pair,port='control') => ({id,bus,component:id,port,pins:{...pins}})
const fixture = () => ({
  kind:'hardware-design',version:1,name:'Tree',primary:'main',groups:[],locks:[],assembly:[],
  components:[component('main','pico'),component('mux','switch'),component('left','display'),component('right','display')],
  buses:[bus('root'),branch('one','mux',0),branch('two','mux',1)],
  connections:[link('left','one'),link('right','two'),link('mux','root')]
})
const report = d => inspect(d,profiles)
const codes = d => report(d).issues.map(i => i.code)

test('siblings share pins and controller but can reuse addresses', () => {
  const d = read(write(fixture()))
  assert.deepEqual(codes(d),[])
  assert.deepEqual(report(d).fixed,['root uses main.i2c1'])
  d.buses[2].via.channel = 0
  assert.deepEqual(codes(d),['address-conflict'])
  d.connections[1].bus = 'root'
  assert.ok(codes(d).includes('address-conflict'))
  d.connections.reverse()
  assert.ok(codes(d).includes('address-conflict'))
})

test('nested switch sees ancestor, invalid paths remain editable', () => {
  const d = fixture()
  d.components[2].profile = 'switch'
  d.buses[2].via.connection = 'left'
  assert.deepEqual(codes(d),['address-conflict'])
  d.buses[1].via.connection = 'left'
  assert.ok(codes(read(write(d))).includes('mux-cycle'))
  d.buses[1].via.connection = 'mux'
  d.buses[1].via.channel = 2
  assert.ok(codes(d).includes('mux-channel'))
  d.buses[1].via.connection = 'right'
  assert.ok(codes(d).includes('mux-path'))
  d.buses[1].via.connection = 'absent'
  assert.ok(codes(d).includes('mux-path'))
  d.buses[1].via.connection = 'mux'
  d.buses[1].controller = 'other'
  assert.ok(codes(d).includes('mux-controller'))
})

test('branches cannot move pins or allocate the same controller on another root', () => {
  const d = fixture()
  d.connections[0].pins = {sda:'GP10',scl:'GP11'}
  assert.ok(codes(d).includes('split-bus'))
  delete d.buses[1].via
  assert.ok(codes(d).includes('resource'))
  d.connections[0].pins = {}
  const plans = proposals(d,profiles).filter(p => p.action.connection === 'left')
  assert.equal(plans.length,4)
  assert.ok(plans.every(p => p.resource === 'i2c0'))
  assert.deepEqual(codes(edit(d,plans[0].action)),[])
})

test('native group actions enumerate full pairs on both controllers without cross-pairing', () => {
  const d = fixture()
  d.connections = [link('mux','root',{})]
  d.buses.length = 1
  d.components.length = 2
  const offers = proposals(d,profiles)
  assert.equal(offers.length,8)
  for (const p of offers) {
    assert.equal(p.action.type,'group')
    const {sda,scl} = p.action.value
    const {native} = board.ports.find(port => port.id === p.resource)
    assert.ok(native.sda.includes(sda) && native.scl.includes(scl))
    assert.deepEqual(codes(edit(d,p.action)),[])
  }
})

test('SDIO complete group and codec needs separate control and audio ports', () => {
  const d = fixture()
  d.components.push(component('slot','card'),component('chip','codec'))
  d.buses.push(bus('storage','sdio'),bus('sound','tdm'))
  d.connections.push(link('slot','storage',{},'slot'),link('chip','sound',audio,'sound'))
  const plan = proposals(d,profiles).find(p => p.action.connection === 'slot')
  const wired = edit(d,plan.action)
  assert.deepEqual(wired.connections[3].pins,sd)
  assert.deepEqual(codes(wired),['unconnected'])
  wired.connections.push({...link('chip','root'),id:'ctrl'})
  assert.deepEqual(codes(read(write(wired))),[])
  assert.ok(report(wired).deferred.some(s => s.includes('cardIO')))
  wired.connections[3].pins.d1 = 'G'
  assert.ok(codes(wired).includes('pin-conflict'))
  wired.connections[4].clock = 'driver'
  assert.ok(codes(wired).includes('unexpected'))
  const malformed = structuredClone(profiles[3])
  malformed.ports[0].signals.pop()
  assert.throws(() => write(malformed),/signals/)
})

test('mux path survives group copying and is bound by locks', () => {
  const d = fixture()
  d.groups.push({id:'tree',name:'Tree',components:d.components.map(c=>c.id),groups:[],ports:[]})
  const locked = edit(d,{type:'lock',connection:'left',signal:'sda',value:true})
  const changed = structuredClone(locked)
  changed.buses[1].via.channel = 1
  assert.throws(() => reconcile(locked,changed),/unlock/)
  const copy = instantiate(d,d,'tree','clone')
  assert.deepEqual(codes(copy),[])
})
