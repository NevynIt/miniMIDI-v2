import assert from 'node:assert/strict'
import { readDesign, writeDesign } from '../../configurator/web/files.mjs'
import {
  items,
  kit,
  coverage,
  missing,
  modules,
  labels,
} from '../../configurator/web/hardware-design/match.mjs'
import { makeDesign, problem } from '../../configurator/web/hardware-design/design.mjs'
import { inspectHardware } from '../apc-emulator/web/standard/designer/hardware.js'
import { firmwareInput, unpackDesign, portableDesign } from '../../configurator/web/model/hardware.mjs'

let count = 0
async function replay(rows, goals = []) {
  const { file, check, design } = await makeDesign(rows, goals)
  const read = await inspectHardware(file)
  const model = unpackDesign(await readDesign(file))
  const reopened = await writeDesign(portableDesign(model.design, model.profiles, model.boards))
  assert.deepEqual(await inspectHardware(reopened), read)
  assert.equal(read.processors.length, coverage(rows).cpus)
  assert.equal(read.processors[0].id, design.primary)
  assert(read.processors.every((p) => p.platform !== 'unspecified'))
  assert.equal(read.requiresReview, check.requiresReview)
  assert.deepEqual(read.review, check.hardware.review)
  // Charlie's peer ports require a controller. Never clear those warnings on a loose YD.
  if (!rows.some((r) => r.code === 'charlie')) assert.deepEqual(read.review, [], JSON.stringify(rows))
  count++
  return design
}
const codes = [...items.keys()]
assert.equal(codes.length, 45)
for (const [i, code] of codes.entries()) {
  const single = [kit(code)]
  assert(items.get(code).features.every((f) => labels[f]))
  if (!problem(single)) await replay(single)
  if (modules.includes(code)) await replay([{ code, qty: 10 }], ['bank'])
  for (const right of codes.slice(i)) {
    const rows = code === right ? [{ code, qty: 2 }] : [...single, kit(right)]
    if (!problem(rows)) await replay(rows)
  }
}
const byCode = (code) => replay([kit(code)])
const hat = await byCode('hat')
assert.equal(hat.extensions.portable.processors[0].gpio.length, 22)
assert(hat.connections.some((l) => l.pins.clk === 'GP30' && l.pins.d3 === 'GP43'))
assert(hat.connections.some((l) => l.port === 'key1' && l.pins.data === 'GP21'))
assert(hat.connections.some((l) => l.port === 'display' && l.pins.mosi === 'GP11'))
const round = await byCode('round')
assert(round.connections.some((l) => l.component.endsWith('imu') && l.pins.sda === 'GP6'))
assert.equal((await byCode('sense')).connections.find((c) => c.port === 'imu').pins.sda, 'P0_07')
assert.equal((await byCode('tab')).connections.find((c) => c.port === 'motion').pins.sda, 'GPIO31')
assert.equal((await byCode('strip')).connections[0].pins.sda, 'GP6')
assert.equal((await byCode('qt')).connections[0].pins.sda, 'GP22')
assert.equal((await byCode('duo')).connections.length, 0)
const bank = await replay([{ code: 'xiao', qty: 10 }], ['bank', 'tdm'])
assert.equal(bank.extensions.portable.processors.length, 10)
assert.equal(bank.buses.length, 0)
assert.deepEqual(bank.extensions.boardGuide.missing, [labels.tdm])
assert.equal(coverage([{ code: 'xiao', qty: 10 }]).total, 4900)
assert.deepEqual(missing([kit('xiao')], ['duo']), ['duo'])
assert.deepEqual(missing([kit('fruit')], ['hub', 'audio', 'host']), [])
assert.deepEqual(missing([kit('nano')], ['pc']), ['pc'])
assert.deepEqual(missing([kit('sense')], ['host']), ['host'])
const r9 = await replay([kit('charlie'), kit('alpha')])
assert.equal(r9.components[0].profile, 'weactR9')
assert.deepEqual(
  r9.connections.map((c) => c.peerPins.data),
  ['GP4', 'GP5'],
)
assert.equal((await replay([kit('pico'), kit('pico2')])).connections[0].peerPins.data, 'GP13')
const stale = structuredClone(hat)
stale.extensions.portable.processors[0].platform = 'RP2040'
assert.throws(() => firmwareInput(stale), /Stale hardware/)
await assert.rejects(inspectHardware(await writeDesign(stale)), /Stale hardware/)
console.log(
  count +
    ' designs round-tripped through Hardware Designer and the bundled Firmware Designer reader. Stale input rejected.',
)
