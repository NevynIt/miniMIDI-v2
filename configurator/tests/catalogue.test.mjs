import test from 'node:test'
import assert from 'node:assert/strict'
import {readFile,readdir} from 'node:fs/promises'
import {standardLibrary,readDesign,writeDesign} from '../web/files.mjs'
import {inspect} from '../web/model/index.mjs'

const library = await standardLibrary()
const profile = id => library.find(p=>p.id===id)
const load = async file => readDesign(new Blob([await readFile('web/designs/'+file)]))
const manifest = JSON.parse(await readFile('web/designs/index.json','utf8'))

test('every listed reference survives file round trip without issues or revision drift', async () => {
  const files = (await readdir('web/designs')).filter(f=>f.endsWith('.yaml'))
  assert.deepEqual(manifest.map(m=>m.file).sort(),files.sort())
  for (const {file,name,description} of manifest) {
    assert.ok(description && /^[a-zA-Z0-9-]+\.yaml$/.test(file))
    const d = await load(file)
    assert.equal(d.name,name)
    assert.deepEqual(await readDesign(await writeDesign(d)),d)
    const report = inspect(d,library)
    assert.deepEqual(report.issues,[],file)
    assert.deepEqual(report.warnings,[],file)
    assert.equal(report.routes.length,d.connections.length)
  }
})

test('Pico header exposes exactly GP0–22 and GP26–28 with matching I²C functions', async () => {
  for (const id of ['pico','pico2']) {
    const p = profile(id)
    assert.equal(p.revision,3)
    const header = [...Array(23).keys(),26,27,28]
    const gp = n => 'GP'+n
    assert.deepEqual([...p.wiring.pins].sort(),header.map(gp).sort())
    const d = await load('alternative.yaml')
    d.components[0].profile = id
    for (const n of [0,1]) {
      const port = p.ports.find(port=>port.id==='i2c'+n)
      for (const [offset,signal] of ['sda','scl'].entries())
        assert.deepEqual([...port.native[signal]].sort(),header.filter(i=>i%4===2*n+offset).map(gp).sort())
      for (const sda of port.native.sda) for (const scl of port.native.scl) {
        d.connections[0].pins = {sda,scl}
        assert.deepEqual(inspect(d,library).issues,[])
      }
    }
    d.components[0].revision = 1
    assert.deepEqual(inspect(d,library).warnings,[{component:'main',profile:id,saved:1,current:3}])
    const wide = await load('sdio.yaml')
    wide.components[0].profile = id
    assert.equal(inspect(wide,library).routes[0].mode,'pio')
    wide.connections[0].pins.d3 = 'GP22'
    assert.ok(inspect(wide,library).issues.length)
  }
})

test('shared channel exposes duplicate OLED address', async () => {
  const d = await load('isolated.yaml')
  d.connections.at(-1).bus = 'leftBus'
  d.buses.pop()
  assert.ok(inspect(d,library).issues.some(i=>i.code==='address-conflict'))
})

test('Base maps retain SPI SD and codec directions, compact has independent faces', async () => {
  for (const id of ['base','baseTwo','compact']) {
    const d = await load(id+'.yaml')
    const pins = link => d.connections.find(c=>c.id===link).pins
    assert.deepEqual(pins('reader'),{miso:'GP16',cs:'GP17',sck:'GP18',mosi:'GP19'})
    assert.deepEqual(pins('pcm'),{bclk:'GP20',fs:'GP21',din:'GP22',dout:'GP23'})
    assert.equal(pins('audioSelect').sda,id==='compact'?'GP4':'GP28')
    assert.equal(pins('panelSelect').sda,id==='compact'?'GP10':'GP28')
    assert.equal(d.components.some(c=>c.profile==='rootMux'),id!=='compact')
    assert.equal(d.locks.length,d.connections.reduce((n,c)=>n+Object.keys(c.pins).length,0))
  }
  assert.equal(profile('codec').ports[0].address.fixed,0x18)
  assert.equal(profile('rootMux').ports[0].address.fixed,0x72)
  assert.deepEqual(profile('mux').ports[0].address.choices,[0x70,0x71,0x73,0x77])
})
