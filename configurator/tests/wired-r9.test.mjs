import test from 'node:test'
import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import { standardLibrary, readDesign, writeDesign } from '../web/files.mjs'
import { inspect, wireState } from '../web/model/index.mjs'
import { portableDesign, firmwareInput } from '../web/model/hardware.mjs'

const library = await standardLibrary()
const reference = await readDesign(new Blob([await readFile('web/designs/wired-r9.yaml')]))

test('Wired R9 preserves the manual jumpers and both processor pin maps on export', async () => {
  const saved = await writeDesign(portableDesign(reference, library))
  const { design, hardware, requiresReview } = firmwareInput(await readDesign(saved))
  assert.equal(requiresReview, false)
  assert.deepEqual(design, reference)
  const [display, outbound, inbound] = design.connections
  assert.deepEqual(display.pins, { sda: 'GP36', scl: 'GP37' })
  assert.equal(hardware.paths[0].address, 0x3c)
  assert.deepEqual(hardware.paths.map(p => p.route.resource), ['i2c0', 'tdmTX', 'tdmRX'])
  assert.deepEqual(hardware.clocks, [{
    driver: 'alpha', bclk: 'GP8', fs: 'GP9', links: ['alphaToCharlie', 'charlieToAlpha']
  }])
  for (const [link, port, data] of [[outbound, 'receive', 'GP4'], [inbound, 'send', 'GP5']]) {
    assert.equal(link.component, 'charlie')
    assert.equal(link.port, port)
    assert.equal(link.clock, 'follower')
    assert.deepEqual(link.pins, { bclk: 'GP8', fs: 'GP9', data })
    assert.deepEqual(link.peerPins, link.pins)
  }
  for (const link of design.connections) for (const signal of Object.keys(link.pins)) {
    const state = wireState(design, link.id, signal)
    assert.equal(state.connected, false)
    assert.equal(state.verification, 'unverified')
  }
  assert.deepEqual(hardware.processors.map(p => [p.id, p.platform, p.gpio.length]),
    [['alpha', 'RP2350B', 48], ['charlie', 'RP2040', 30]])
  for (const { id, gpio } of hardware.processors) {
    const active = gpio.filter(p => !p.reserved)
    const pins = ['GP4', 'GP5', 'GP8', 'GP9']
    if (id === 'alpha') pins.push('GP36', 'GP37')
    assert.deepEqual(active.map(p => p.pin), pins)
    assert.deepEqual(active.filter(p => p.state === 'shared').map(p => p.pin), ['GP8', 'GP9'])
    assert.ok(active.every(p => p.users.length))
  }
})

test('Wired R9 rejects an unrelated peer pin or a second clock driver', () => {
  const d = structuredClone(reference)
  d.connections[2].peerPins.data = 'GP0'
  assert.ok(inspect(d, library).issues.some(i => i.code === 'unavailable'))
  d.connections[2].peerPins.data = 'GP5'
  d.connections[2].clock = 'driver'
  assert.ok(inspect(d, library).issues.some(i => i.code === 'clock'))
})
