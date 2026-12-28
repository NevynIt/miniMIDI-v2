import test from 'node:test'
import assert from 'node:assert/strict'
import {readFile, readdir} from 'node:fs/promises'
import {execFileSync} from 'node:child_process'
import {inspect} from '../web/model/index.mjs'
import {readLibrary, writeLibrary, standardLibrary, readDesign, writeDesign} from '../web/files.mjs'

const file = async path => new File([await readFile('web/' + path)], path)
const draft = () => file('examples/design.yaml').then(readDesign)
const zip = (name = 'personal.yml', body = null) => new File([execFileSync('python3', ['-c', `
import io, sys, zipfile
b = io.BytesIO()
with zipfile.ZipFile(b, 'w', compression=8) as z:
    z.writestr(sys.argv[1], sys.stdin.buffer.read() or open('web/examples/oled.yaml','rb').read())
sys.stdout.buffer.write(b.getvalue())`, name], {input: body ?? ''})], 'personal.zip')

test('standard matches all sources and H01 roles', async () => {
  const profiles = await standardLibrary()
  const sources = (await readdir('web/catalogue')).filter(f=>f.endsWith('.yaml')).map(f=>f.slice(0,-5))
  assert.deepEqual(profiles.map(p => p.id).sort(), ['pico','oled',...sources].sort())
  for (const p of profiles) {
    const dir = ['pico','oled'].includes(p.id) ? 'examples' : 'catalogue'
    assert.deepEqual(await readLibrary(await file(dir + '/' + p.id + '.yaml')), [p])
  }
  assert.deepEqual(profiles[3].ports[0].signals, ['sck','mosi','miso','cs'])
  assert.deepEqual(profiles[4].ports[0].signals, ['bclk','lrclk','din'])
  assert.deepEqual(await readLibrary(zip()), [profiles[2]])
})

test('personal edits survive export, latest active revision warns without mutating draft', async () => {
  const profiles = await standardLibrary(), design = await draft()
  const edited = structuredClone(profiles[2])
  edited.revision++
  edited.ports[0].address.fixed = 61
  profiles.push(edited)
  const archive = await writeLibrary(profiles)
  execFileSync('python3', ['-c', 'import zipfile,io,sys; z=zipfile.ZipFile(io.BytesIO(sys.stdin.buffer.read())); assert len(z.namelist())==int(sys.argv[1]) and z.testzip() is None', String(profiles.length)],
    {input: Buffer.from(await archive.arrayBuffer())})
  const active = await readLibrary(archive)
  assert.deepEqual(active, profiles)
  const saved = await readDesign(await writeDesign(design))
  const {warnings, resolved} = inspect(saved, active.reverse())
  assert.deepEqual(warnings, [{component:'screen', profile:'oled', saved:1, current:2}])
  assert.deepEqual(resolved.get('screen'), edited)
  assert.deepEqual(saved, await draft())
  assert.equal((await standardLibrary())[2].ports[0].address.fixed, 60)
})

test('reject invalid documents, duplicates, unsafe names, corrupt and oversized archives', async () => {
  const [p] = await standardLibrary()
  await assert.rejects(writeLibrary([p,p]), /Duplicate/)
  await assert.rejects(writeDesign(p), /kind/)
  await assert.rejects(readLibrary(await file('examples/design.yaml')), /kind/)
  await assert.rejects(readDesign(new Blob(['bad'])), /kind/)
  await assert.rejects(readLibrary(zip('../bad.yaml')), /top-level/)
  await assert.rejects(readLibrary(zip('big.yaml','x'.repeat(262145))), /too large/)
  await assert.rejects(readLibrary(new Blob([new Uint8Array(4194305)])), /exceeds/)
  const bytes = new Uint8Array(await (await writeLibrary([p])).arrayBuffer())
  bytes[50] ^= 1
  await assert.rejects(readLibrary(new Blob([bytes])), /checksum/)
  await assert.rejects(readLibrary(new Blob([bytes.slice(0,20)])), /ZIP/)
  const compressed = new Uint8Array(await zip().arrayBuffer())
  const view = new DataView(compressed.buffer)
  view.setUint32(22, 1, true)
  view.setUint32(view.getUint32(compressed.length - 22 + 16, true) + 24, 1, true)
  await assert.rejects(readLibrary(new Blob([compressed])), /expanded/)
})
