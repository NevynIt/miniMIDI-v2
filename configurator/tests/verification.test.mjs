import test from 'node:test'
import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import { read, inspect, edit, wireState, write } from '../web/model/index.mjs'
import { standardLibrary } from '../web/files.mjs'
import { portableDesign, firmwareInput } from '../web/model/hardware.mjs'
import {
  applyMeasurement,
  confirmLeads,
  diagnosticPlan,
  importReport,
  manualCheck,
  observations,
  reconcileChecks,
} from '../web/verification/model.mjs'
import { measure, identify } from '../web/verification/serial.mjs'

const library = await standardLibrary()
const load = async (name) =>
  read(await readFile('web/designs/' + name + '.yaml', 'utf8'))
const wired = await load('wired-r9')
const inspectNow = (d) => inspect(d, library)
const plan = (d) => diagnosticPlan(d, inspectNow(d))
const ready = plan(wired).reduce(confirmLeads, wired)
const at = '2026-12-29T04:20:00.000Z'
const oled = { test: 'oled', at, alpha: { cmd: 'oled', ok: true } }
const counters = { ok: true, cmd: 'tdm', frames: 128, errors: 0 }
const tdm = { test: 'tdm', at, alpha: counters, charlie: counters }
const report = {
  kind: 'minimidi-wired-r9',
  version: 1,
  build: 'H28',
  measurements: [oled, tdm],
}
const apply = (d, fixture = report) => importReport(d, inspectNow(d), fixture)
const checked = apply(ready)
const handoff = (d) =>
  firmwareInput(read(write(portableDesign(d, library, {}))))

test('declared leads and pins gate a local check, without scanning candidates', async () => {
  for (const name of ['compute-pair', 'pico-display', 'base'])
    assert.deepEqual(plan(await load(name)), [])
  assert.deepEqual(
    plan(wired).map((t) => [t.id, t.ready]),
    [
      ['oled', false],
      ['tdm', false],
    ],
  )
  assert.throws(() => apply(wired), /Confirm/)
  assert.equal(wired.assembly.length, 0)
  assert.ok(
    ready.assembly.every((w) => w.connected && w.verification === 'unverified'),
  )
  assert.ok(
    checked.assembly.every((w) => w.connected && w.verification === 'verified'),
  )
  assert.equal(
    checked.extensions.verification.records[0].result,
    'acknowledged',
  )
  assert.deepEqual(
    handoff(checked).verification,
    checked.extensions.verification.records,
  )
  assert.equal(handoff(checked).requiresReview, false)
})

test('an edit to any tested path clears its entire measurement, while preserving other tests', () => {
  for (const change of [
    (d) => (d.connections[2].peerPins.data = 'GP4'),
    (d) => (d.connections[2].clock = 'driver'),
    (d) => (d.connections[2].pins.data = 'GP4'),
    (d) => (d.connections[1].port = 'send'),
  ]) {
    const next = structuredClone(checked)
    change(next)
    assert.ok(!plan(next).some((t) => t.id === 'tdm'))
    assert.throws(() => apply(next))
    const clean = reconcileChecks(next, inspectNow(next))
    assert.ok(
      clean.assembly.every(
        (r) =>
          r.verification === 'unverified' || r.connection === 'displayLink',
      ),
    )
  }
  const unplug = edit(checked, {
    type: 'progress',
    connection: 'displayLink',
    signal: 'sda',
    value: { connected: false },
  })
  const clean = handoff(unplug)
  assert.equal(
    wireState(clean.design, 'displayLink', 'scl').verification,
    'unverified',
  )
  assert.deepEqual(
    clean.verification.map((r) => r.test),
    ['tdm'],
  )
  const changed = structuredClone(library)
  changed.find((p) => p.id === 'oled').ports[0].address.fixed = 61
  assert.ok(
    !diagnosticPlan(ready, inspect(ready, changed)).some(
      (t) => t.id === 'oled',
    ),
  )
})

test('a failed paired transfer stays connected and is flagged to the firmware reader', () => {
  const failed = applyMeasurement(checked, inspectNow(checked), {
    ...tdm,
    charlie: { ...counters, ok: false, frames: 0 },
  })
  assert.equal(
    wireState(failed, 'alphaToCharlie', 'data').verification,
    'failed',
  )
  assert.ok(wireState(failed, 'alphaToCharlie', 'data').connected)
  assert.ok(handoff(failed).requiresReview)
  assert.throws(() => apply(failed), /conflicts/)
  const newer = structuredClone(report)
  newer.measurements[1].at = '2026-12-29T04:21:00Z'
  assert.ok(!handoff(apply(failed, newer)).requiresReview)
})

test('a manual observation records a function independently from a bus reply', () => {
  const failed = manualCheck(
    checked,
    inspectNow(checked),
    'screen',
    'failed',
    'Screen stays dark.',
    true,
  )
  const captured = handoff(failed)
  assert.ok(captured.requiresReview)
  assert.equal(captured.verification.at(-1).disabled, true)
  assert.equal(wireState(failed, 'displayLink', 'sda').verification, 'verified')
  const restored = manualCheck(
    failed,
    inspectNow(failed),
    'screen',
    'passed',
    'Pattern visible.',
  )
  assert.equal(handoff(restored).requiresReview, false)
  assert.throws(
    () => manualCheck(failed, inspectNow(failed), 'screen', 'passed', ''),
    /Describe/,
  )
})

test('wrong report, duplicate check, missing reply and fabricated success cannot partially apply', () => {
  for (const invalid of [
    { ...report, build: 'H29' },
    { ...report, measurements: [oled, oled] },
    { ...report, measurements: [oled, { ...tdm, charlie: null }] },
    {
      ...report,
      measurements: [{ ...tdm, alpha: { ...counters, frames: 0 } }],
    },
    { ...report, measurements: [{ ...oled, test: 'bootsel' }] },
  ])
    assert.throws(() => apply(ready, invalid))
  assert.ok(!ready.extensions)
})

function port(
  board,
  log,
  uid = board === 'A' ? 'A1257247063E2178' : '50447350C057631C',
) {
  return {
    async open() {
      let controller
      this.readable = new ReadableStream({
        start(c) {
          controller = c
        },
      })
      this.writable = new WritableStream({
        write(chunk) {
          const cmd = new TextDecoder().decode(chunk).trim()
          log.push([board, cmd])
          const answer =
            cmd === 'id'
              ? { ok: true, cmd, build: 'H28', board, uid }
              : cmd === 'tdm'
                ? counters
                : { cmd, ok: true }
          const bytes = new TextEncoder().encode(
            JSON.stringify(answer) + '\r\n',
          )
          controller.enqueue(bytes.slice(0, 8))
          controller.enqueue(bytes.slice(8))
        },
      })
    },
    async setSignals() {},
    async close() {
      this.closed = true
    },
  }
}

test('re-identify both ports, arm the receiver before the clock, close on a changed identity', async () => {
  const log = [],
    ports = {}
  for (const name of ['A', 'C'])
    ports[name] = await identify({ requestPort: () => port(name, log) }, name)
  assert.ok((await measure(ports, 'tdm', () => true)).charlie.ok)
  assert.deepEqual(log.slice(-4), [
    ['A', 'id'],
    ['C', 'id'],
    ['C', 'tdm'],
    ['A', 'tdm'],
  ])
  ports.A.uid = 'wrong'
  await assert.rejects(
    measure(ports, 'oled', () => true),
    /changed/,
  )
  assert.equal(log.at(-1)[1], 'id')
  assert.ok(ports.A.port.closed)
  await assert.rejects(
    identify({ requestPort: () => port('C', log) }, 'A'),
    /not running/,
  )
})

test('correct role, unknown board identity cannot enable any pin tests', async () => {
  const log = []
  await assert.rejects(
    identify({ requestPort: () => port('A', log, '1234567890ABCDEF') }, 'A'),
    /not running/,
  )
  assert.deepEqual(log, [['A', 'id']])
})
