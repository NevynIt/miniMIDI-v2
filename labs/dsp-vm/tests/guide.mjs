import fs from 'node:fs'
import assert from 'node:assert/strict'
import { Engine } from '../web/engine.js'
import { lesson } from '../web/lesson.js'
import { instructions } from '../web/opcodes.js'
import { codeOffset } from '../web/bytes.js'

const specs = [...fs.readFileSync('include/dsp/ops.inc', 'utf8').matchAll(/INST\((\w+),"(\w*)"\)/g)]
assert.deepEqual(
  instructions.map((op) => op.name),
  specs.map((row) => row[1]),
)
for (const [i, entry] of instructions.entries()) {
  assert.equal(entry.args ? entry.args.split(',').length : 0, specs[i][2].length, entry.name)
  for (const name of entry.related)
    assert(
      instructions.some((e) => e.name === name),
      name,
    )
}
for (const mode of ['FLOAT32', 'FIXED16', 'FIXED32', 'FLOAT64']) {
  const engine = new Engine(await WebAssembly.compile(fs.readFileSync('dist/' + mode + '.wasm')))
  const bits = engine.build('block:\nret', 48000).binary[5]
  for (const [i, entry] of instructions.entries()) {
    const demo = lesson(engine, entry, bits)
    assert.equal(demo.bytes[0], i, entry.name)
    assert.equal(demo.source[demo.line - 1].trim().split(' ')[0], entry.name)
    const { work, after } = demo.step()
    const cost = { '1 + N': 5, '1 + 6N': 25, '2–5': 4 }[entry.cost] ?? Number(entry.cost)
    assert.equal(work, cost, entry.name)
    if (entry.name === 'clip' && mode.startsWith('FIXED')) assert.deepEqual(demo.before, after)
    else assert.notDeepEqual(demo.before, after, entry.name)
    if (entry.name === 'next') {
      assert(after[0] > 0.99)
      assert.equal(after[1], 3 * 2 ** (bits - 3))
    }
    if (entry.name === 'add') assert.equal(after[0] > 1, mode.startsWith('FLOAT'))
  }
  // The target PC crosses a page boundary. B is low and C is high.
  const source = 'block:\njnz r2, far\n' + 'inc r0\n'.repeat(259) + 'far:\nret'
  const { binary } = engine.build(source, 48000)
  const start = codeOffset(binary, 261)
  assert.deepEqual([...binary.subarray(start, start + 4)], [0x11, 2, 4, 1])
  assert.throws(() => codeOffset(binary, 260))
  console.log(mode, instructions.length, 'guide examples and branch encoding passed')
}
