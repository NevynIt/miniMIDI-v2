// Run beside a temporary web/ overlay as documented in H13.
import assert from 'node:assert/strict'
import {readFile} from 'node:fs/promises'
import {standardLibrary} from './web/files.mjs'
import {read,write,inspect,proposals,edit} from './web/model/index.mjs'

const library = await standardLibrary()
const source = name => readFile(new URL('./web/designs/' + name,import.meta.url),'utf8')
for (const {file} of JSON.parse(await source('index.json'))) {
  const d = read(await source(file))
  const report = inspect(read(write(d)),library)
  assert.deepEqual(report.issues,[], file + ' ' + JSON.stringify(report.issues))
  console.log(file,'passed')
}
for (const id of ['pico','pico2']) {
  const board = library.find(p => p.id === id)
  const d = read(await source('alternative.yaml'))
  d.components.find(c => c.id === d.primary).profile = id
  d.connections[0].pins = {}
  const offers = proposals(d,library).filter(p => p.action.type === 'group')
  for (const resource of ['i2c0','i2c1']) {
    const {native} = board.ports.find(port => port.id === resource)
    const groups = offers.filter(p => p.resource === resource)
    assert.equal(groups.length,native.sda.length * native.scl.length)
    for (const {action} of groups) assert.deepEqual(inspect(edit(d,action),library).issues,[])
    console.log(id,resource,groups.length,'pairs')
  }
}
