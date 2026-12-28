import test from 'node:test'
import assert from 'node:assert/strict'
import {readFile} from 'node:fs/promises'
import {standardLibrary,readDesign,writeDesign} from '../web/files.mjs'
import {read,write,edit,inspect,proposals,addGroup,extractGroup,instantiate,
  wireState,removeConnection,reconcile} from '../web/model/index.mjs'

const load = async path => read(await readFile('web/'+path+'.yaml','utf8'))
const panel = await load('model/panel')
const conflict = await load('examples/conflict')
const profiles = await standardLibrary()
const state = d => wireState(d,'screenLink','sda')
const pin = {connection:'screenLink',signal:'sda'}

test('omit external-only buses but keep internal connections and nested exposed buses', () => {
  const d = addGroup(conflict,{id:'box',name:'Box',components:['main','screen'],groups:[],
    ports:[{id:'ext',bus:'displayBus'}]})
  const part = extractGroup(d,'box')
  assert.deepEqual(part.buses.map(b=>b.id),['displayBus'])
  assert.deepEqual(part.locks,[])
  assert.deepEqual(inspect(instantiate(blank(),part,'box','kit'),profiles).wiringIssues,[])
  d.groups[0].ports = [{id:'slot',bus:'cards'}]
  const outer = addGroup(d,{id:'case',name:'Case',components:[],groups:['box'],ports:[]})
  assert.deepEqual(extractGroup(outer,'case').buses,d.buses)
})

function blank() {
  return {...conflict,primary:null,components:[],buses:[],connections:[],locks:[]}
}

test('round trip nested assembly and detect external address on same bus after reuse', async () => {
  const source = await readDesign(await writeDesign(panel))
  assert.deepEqual(source,panel)
  assert.deepEqual(state(source),{connected:true,verification:'unverified',colour:'blue'})
  const other = await load('examples/design')
  other.components.push({id:'kit-main',profile:'pico',revision:1})
  const d = instantiate(other,source,'panel','kit')
  const bus = d.groups.find(g=>g.id==='kit').ports[0].bus
  assert.equal(d.buses[0].controller,'kit-main-2')
  assert.equal(d.groups[0].ports[0].bus,bus)
  assert.equal(d.connections[0].id,d.locks[0].connection)
  assert.equal(wireState(d,d.connections[0].id,'sda').connected,false)
  assert.equal(other.groups.length,0)
  assert.throws(()=>instantiate(d,source,'panel','kit'),/unused/)
  d.connections.push({id:'outer',bus,component:'screen',port:'display',pins:{sda:'GP6',scl:'GP7'}})
  const issues = inspect(read(write(d)),profiles).wiringIssues
  assert.deepEqual(issues.map(i=>i.code),['address-conflict'])
  assert.match(issues[0].message,/0x3c/)
})

test('reject cycles, duplicate membership and inaccessible ports', () => {
  const d = structuredClone(panel)
  d.groups[0].groups.push('panel')
  assert.throws(()=>write(d),/cycle/)
  assert.throws(()=>addGroup(panel,{...panel.groups[0],id:'dup'}),/one parent/)
  d.groups[0].groups = []
  d.groups[0].ports = []
  assert.throws(()=>write(d),/exposed by child/)
})

test('move and remove clear evidence while locks remain independent', () => {
  const d = structuredClone(panel)
  d.assembly[0].verification = 'failed'
  assert.throws(()=>edit(d,{type:'progress',...pin,value:{verification:'verified'}}))
  const unchecked = edit(d,{type:'progress',...pin,value:{connected:false}})
  assert.equal(state(unchecked).verification,'failed')
  const next = edit(d,{type:'pin',...pin,value:'GP10'})
  assert.deepEqual(state(next),{connected:false,colour:'blue',verification:'unverified'})
  assert.equal(state(d).connected,true)
  assert.throws(()=>removeConnection(d,'screenLink'),/unlock/)
  const unlocked = edit(d,{type:'lock',...pin,signal:'scl',value:false})
  assert.deepEqual(removeConnection(unlocked,'screenLink').assembly,[])
  assert.deepEqual(edit(d,{type:'pin',...pin,value:null}).assembly,[])
  const manual = structuredClone(d)
  manual.connections[0].pins.sda='GP10'
  assert.equal(state(manual).connected,false)
  assert.deepEqual(reconcile(d,manual),next)
})

test('prefer untouched wires while retaining unlocked connected alternatives', () => {
  const lib = structuredClone(profiles)
  lib.find(p=>p.id==='pico').ports[0].native.sda.push('GP10')
  const d = edit(conflict,{type:'progress',...pin,value:{connected:true}})
  const free = edit(d,{type:'lock',connection:'reader',signal:'cs',value:false})
  const offers = proposals(free,lib)
  assert.equal(offers[0].action.connection,'reader')
  const move = offers.find(o=>o.action.connection==='screenLink')
  assert.equal(state(edit(free,move.action)).connected,false)
  assert.equal(state(free).connected,true)
  assert.equal(proposals(edit(d,{type:'lock',...pin,value:true}),lib).length,0)
})
