// Run from configurator with node tests/h30-replay.mjs.
import assert from 'node:assert/strict'
import { readFileSync } from 'node:fs'
import { read, edit, inspect } from '../web/model/index.mjs'
import { firmwareInput } from '../web/model/hardware.mjs'
import { standardLibrary } from '../web/files.mjs'
import { importReport } from '../web/verification/model.mjs'

const project = read(readFileSync('web/verification/wired-r9-recorded.yaml', 'utf8'))
const report = JSON.parse(readFileSync('evidence/H29/wired-r9.json'))
const library = await standardLibrary()
const replay = (d, input) => importReport(d, inspect(d, library), input)
const timeout = structuredClone(report)
timeout.measurements = timeout.measurements.filter(m => m.test === 'tdm')
const [tdm] = timeout.measurements
tdm.at = '2026-12-29T09:14:00Z'
tdm.charlie.frames = 0
assert.throws(() => replay(project, timeout), /counters/)
tdm.charlie.ok = false
const failed = replay(project, timeout)
assert.ok(firmwareInput(failed).requiresReview)
const unplugged = edit(project, {
  type: 'progress', connection: 'displayLink', signal: 'sda', value: { connected: false },
})
assert.throws(() => replay(unplugged, report))
const results = firmwareInput(unplugged).verification
assert.ok(results.some(r => r.test === 'tdm' && r.result === 'passed'))
assert.ok(!results.some(r => r.test === 'oled'))
assert.ok(!results.some(r => r.component === 'screen'))
const reconnected = edit(unplugged, {
  type: 'progress', connection: 'displayLink', signal: 'sda', value: { connected: true },
})
assert.ok(!firmwareInput(reconnected).verification.some(r => r.component === 'screen'))
assert.throws(() => replay(failed, report), /older/)
assert.ok(firmwareInput(failed).requiresReview)
console.log('Stale observations retired on disconnect. Older reports rejected.')
