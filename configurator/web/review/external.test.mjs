import test from 'node:test'
import assert from 'node:assert/strict'
import {readFile} from 'node:fs/promises'
import {execFileSync} from 'node:child_process'
import {example} from '../examples/index.mjs'
import {read, inspect, write} from '../model/index.mjs'

const file = url => readFile(url, 'utf8')
const fixture = name => file(new URL('./fixtures/' + name + '.yaml', import.meta.url))
const {design, profiles} = await example(file)
const deskText = await fixture('desk')
const panelText = await fixture('panel')
const desk = read(deskText, 'hardware-design')
const panel = read(panelText, 'hardware-profile')
const expected = {
  kind: 'hardware-design', version: 1, name: 'Desk: display #2', primary: 'host',
  components: [
    {id: 'front', revision: 1, profile: 'oled'},
    {id: 'host', revision: 1, profile: 'pico'},
    {id: 'spare', revision: 7, profile: 'custom_sd'}
  ],
  locks: [], assembly: [], connections: [], groups: [], buses: []
}
const picoChange = {component: 'host', profile: 'pico', saved: 1, current: 3}
const missing = {code: 'missing-profile', component: 'spare', profile: 'custom_sd'}
const choices = {choices: [60, 61], method: 'Solder bridge'}

test('external edit replaces the fixed constraint without assigning an address', () => {
  const initial = inspect(design, profiles)
  assert.deepEqual(initial.resolved.get('screen').ports[0].address, {fixed: 60})
  const pico = initial.resolved.get('main')
  assert.equal(pico.revision, 3)
  assert.deepEqual(pico.ports.find(p => p.id === 'i2c1').native, {
    sda: ['GP6','GP2','GP10','GP14','GP18','GP22','GP26'],
    scl: ['GP7','GP3','GP11','GP15','GP19','GP27']
  })
  const edited = inspect(design, [...profiles, panel])
  assert.deepEqual(edited.resolved.get('screen').ports[0].address, choices)
  assert.deepEqual(edited.issues.map(i => i.code).sort(), ['choose-address', 'unconnected'])
  assert.deepEqual(read(write(panel)), panel)
})

test('highest numeric revision in either order, unresolved reference preserved', () => {
  const second = read(panelText.replace('revision: 10', 'revision: 2'))
  const library = [...profiles, second, panel]
  const before = structuredClone(library)
  for (const active of [library, library.toReversed()]) {
    const result = inspect(desk, active)
    assert.equal(result.incomplete, true)
    assert.equal(result.resolved.has('spare'), false)
    assert.deepEqual(result.resolved.get('front'), panel)
    assert.deepEqual(result.warnings, [{component: 'front', profile: 'oled', saved: 1, current: 10}, picoChange])
    assert.deepEqual(result.issues.filter(i => i.code === 'missing-profile'), [missing])
    assert.deepEqual(desk, expected)
    assert.deepEqual(library, before)
  }
  assert.throws(() => inspect(desk, [...library, read(panelText)]))
})

test('older local library wins over the saved revision without rewriting it', () => {
  const newer = read(deskText.replace('revision: 1', 'revision: 10'))
  const result = inspect(newer, profiles)
  assert.deepEqual(result.warnings, [{component: 'front', profile: 'oled', saved: 10, current: 1}, picoChange])
  assert.deepEqual(result.resolved.get('front').ports[0].address, {fixed: 60})
  assert.equal(newer.components[0].revision, 10)
})

test('deliberate save and two fresh processes using only the supplied YAML', async () => {
  // Caller records the resolved revision on a copy per the v1 model contract.
  const saved = structuredClone(desk)
  const {resolved} = inspect(desk, [...profiles, panel])
  for (const c of saved.components) c.revision = resolved.get(c.id)?.revision ?? c.revision
  const wanted = structuredClone(expected)
  wanted.components[0].revision = 10
  wanted.components[1].revision = 3
  const api = new URL('../model/index.mjs', import.meta.url)
  const child = `
    import {read, write, inspect} from '${api}'
    import {readFileSync} from 'node:fs'
    const [text, ...library] = JSON.parse(readFileSync(0, 'utf8'))
    const draft = read(text, 'hardware-design')
    const result = inspect(draft, library.map(s => read(s, 'hardware-profile')))
    console.log(JSON.stringify({draft, next: write(draft), issues: result.issues,
      warnings: result.warnings, address: result.resolved.get('front').ports[0].address}))
  `
  let text = write(saved)
  for (let pass = 0; pass < 2; pass++) {
    const input = JSON.stringify([text, panelText, await file(new URL('../examples/pico.yaml', import.meta.url))])
    const result = JSON.parse(execFileSync(process.execPath, ['--input-type=module', '-e', child], {input}))
    assert.deepEqual(result.draft, wanted)
    assert.deepEqual(result.address, choices)
    assert.deepEqual(result.warnings, [])
    assert.deepEqual(result.issues.filter(i => i.code === 'missing-profile'), [missing])
    assert.ok(result.issues.some(i => i.code === 'choose-address' && i.component === 'front'))
    text = result.next
  }
  assert.deepEqual(desk, expected)
})

test('blank and peripheral-primary drafts are saveable but incomplete', () => {
  for (const [draft, code] of [
    [{...desk, primary: null, components: []}, 'missing-primary'],
    [{...desk, primary: 'front'}, 'invalid-primary']
  ]) {
    const reopened = read(write(draft))
    assert.deepEqual(reopened, draft)
    const result = inspect(reopened, profiles)
    assert.equal(result.incomplete, true)
    assert.ok(result.issues.some(i => i.code === code))
  }
})

for (const [label, text] of [
  ['syntax', await fixture('malformed')],
  ['reserved high address', await fixture('invalid')],
  ['reserved low address', panelText.replace('0x3C', '7')],
  ['duplicate choices', panelText.replace('61', '60')],
  ['missing method', panelText.split('    method:')[0]],
  ['duplicate key', panelText + 'revision: 3\n'],
  ['multiple documents', deskText + '---\n' + panelText],
  ['unsupported format', deskText.replace('version: 1', 'version: 2')],
  ['duplicate component', deskText.replace('id: spare', 'id: front')],
  ['unsupported lock', deskText.replace('locks: []', 'locks: [GP6]')]
]) test('reject ' + label, () => assert.throws(() => read(text)))

test('supply the missing reader without changing the saved project', async () => {
  const reopened = read(write(desk))
  const reader = read(await fixture('reader'), 'hardware-profile')
  const result = inspect(reopened, [...profiles, reader])
  assert.deepEqual(reopened, expected)
  assert.deepEqual(result.resolved.get('spare').ports[0].signals, ['SCK', 'MOSI', 'MISO', 'CS'])
  assert.deepEqual(result.issues.filter(i => i.component === 'spare'),
    [{code: 'unconnected', component: 'spare', port: 'card'}])
  assert.equal(result.incomplete, true)
})
