import test from 'node:test'
import assert from 'node:assert/strict'
import {readFile} from 'node:fs/promises'
import {example} from '../web/examples/index.mjs'
import {read, write, inspect} from '../web/model/index.mjs'

const {design, profiles} = await example(url => readFile(url, 'utf8'))
const [pico, oled] = profiles
const reload = value => read(write(value))
test('offline examples round trip and retain unresolved ports', () => {
  for (const value of [...profiles, design]) assert.deepEqual(reload(value), value)
  assert.equal(oled.ports[0].address.fixed, 60)
  assert.ok(pico.ports[0].native.sda.includes('GP6') && pico.ports[0].native.scl.includes('GP7'))
  assert.deepEqual(inspect(reload(design), profiles).issues,
    [{code: 'unconnected', component: 'screen', port: 'display'}])
})
test('malformed text and unsupported fields fail closed', () => {
  const yaml = write(design)
  for (const bad of ['[', '', yaml + 'name: duplicate', yaml + 'extra: true',
    yaml + '---\n{}', yaml.replace('version: 1', 'version: 2'),
    yaml.replace('id: screen', 'id: main'), yaml.replace('locks: []', 'locks: [x]')])
    assert.throws(() => read(bad))
  assert.throws(() => read(yaml, 'hardware-profile'), /kind/)
  for (const fixed of [7, 120, '60', 3.2, null]) {
    const bad = structuredClone(oled)
    bad.ports[0].address.fixed = fixed
    assert.throws(() => write(bad), /address.fixed/)
  }
})
test('drafts stay editable with missing or unsuitable targets', () => {
  const empty = reload({...design, primary: null, components: []})
  assert.equal(inspect(empty, []).issues[0].code, 'missing-primary')
  assert.equal(inspect(design, [pico]).issues[0].code, 'missing-profile')
  assert.equal(inspect({...design, primary: 'screen'}, profiles).issues[0].code, 'invalid-primary')
  const host = {...pico, type: 'platform', ports: []}
  assert.equal(inspect({...design, components: design.components.slice(0, 1)}, [host]).incomplete, false)
})
test('latest active revision rechecks choices without rewriting saved references', () => {
  const newer = structuredClone(oled)
  newer.revision = 2
  newer.ports[0].address = {choices: [60, 61], method: 'Solder bridge'}
  const before = write(design)
  const result = inspect(design, [reload(newer), ...profiles])
  assert.equal(result.resolved.get('screen').revision, 2)
  assert.deepEqual(result.warnings, [{component: 'screen', profile: 'oled', saved: 1, current: 2}])
  assert.equal(result.issues.at(-1).code, 'choose-address')
  assert.equal(write(design), before)
  assert.throws(() => inspect(design, [...profiles, oled]), /unique catalogue/)
})
