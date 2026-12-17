import fs from 'node:fs'
import assert from 'node:assert/strict'
import { Engine } from '../web/engine.js'
import { Machine } from '../web/machine.js'
import { tone, playPhrase, rate } from '../web/guide-audio.js'
import { lesson } from '../web/lesson.js'
import { instructions } from '../web/opcodes.js'
import { declarations, declarationGroups, declarationLine } from '../web/declarations.js'
import { operands, operandGroups } from '../web/operands.js'
import { codeOffset } from '../web/bytes.js'

const read = (file) => fs.readFileSync(file, 'utf8')
const guide = read('web/guide.html')
const snippets = Array.from(
  guide.matchAll(/<pre\b[^>]*data-assemble[^>]*>([\s\S]*?)<\/pre\s*>/g),
  (m) => m[1],
)
assert.equal(snippets.length, 3)
const ids = Array.from(guide.matchAll(/\bid="([^"]+)"/g), (m) => m[1])
assert.equal(new Set(ids).size, ids.length, 'duplicate anchor')
for (const [, anchor] of guide.matchAll(/href="#([^"]+)"/g))
  assert(ids.includes(anchor) || instructions.some((op) => 'op-' + op.name === anchor) ||
    Object.keys(declarations).some((key) => 'decl-' + key.slice(1) === anchor), anchor)

// Each placeholder in an opcode signature must lead to a worked example using that role.
const roles = new Map(instructions.map((op) => [op.name, op.args.split(', ').filter(Boolean)]))
assert.deepEqual(new Set([...roles.values()].flat()), new Set(Object.keys(operands)))
for (const [groups, entries] of [
  [declarationGroups, declarations],
  [operandGroups, operands],
]) {
  assert.deepEqual(Object.values(groups).flat().sort(), Object.keys(entries).sort())
}
for (const [name, entry] of Object.entries(operands)) {
  const [opcode, ...args] = entry.good.split(/[, ]+/)
  const position = roles.get(opcode).indexOf(name)
  assert(args[position], name)
}
function reference(module, engine) {
  for (const [key, d] of Object.entries(declarations)) {
    const build = (line) => {
      if (key.startsWith('@')) {
        if (key === '@route') return new Machine(module, rate, [d.use.replace(declarationLine(key),line)])
        const ending = key === '@part' ? '' : 'block:\nret'
        return new Machine(module, rate, [[line, d.use, ending].join('\n')])
      }
      return engine.build([line, 'sample:', d.use, 'ret'].join('\n'), rate)
    }
    const vm = build(declarationLine(key))
    if (vm instanceof Machine) {
      vm.start([], [])
      assert.equal(vm.f.rackDrive(-1, -1, 0, 0, 0), 0, key)
    } else assert.equal(vm.f.render(4, 6, -1), 0, key)
    assert.throws(() => build(d.bad), key)
  }
  for (const [key, d] of Object.entries(operands)) {
    const build = (line) => engine.build(['block:', d.setup ?? '', line, 'ret'].join('\n'), rate)
    build(d.good)
    assert.equal(engine.f.render(4, 6, -1), 0, key)
    assert.throws(() => build(d.bad), key)
  }
}
function workshops(module, engine) {
  const f = engine.f
  for (const src of snippets) {
    engine.build(src, rate)
    engine.inputs[0].fill(0)
    engine.inputs[0][0] = 0.5
    assert.equal(f.render(128, 6, -1), 0)
    if (src.includes('call shape')) {
      assert.equal(engine.outputs[0][0], 0.25)
      assert.equal(engine.outputs[0][1], 0)
    } else if (src.includes('.buffer history')) {
      // The dry impulse returns exactly 200 ms later.
      engine.inputs[0][0] = 0
      for (let i = 0; i < 75; i++) {
        assert(engine.outputs[0].subarray(0, 128).every((sample) => sample === 0))
        assert.equal(f.render(128, 6, -1), 0)
      }
      assert.equal(engine.outputs[0][0], 0.5)
    } else {
      assert(Math.abs(f.value(8) - 0.3) < 0.00004)
      assert(Math.abs(f.value(9) - 0.4) < 0.00004)
      assert.equal(f.render(128, 6, -1), 0)
      assert(Math.abs(f.value(9) - 0.2) < 0.00004)
    }
  }
  engine.build(read('examples/tone.dsp'), rate)
  for (const [cc, want] of [
    [null, 220],
    [0, 55],
    [64, 55 * 16 ** (64 / 127)],
    [127, 880],
  ]) {
    const { hz, step, audio, fraction } = tone(engine, cc)
    assert(Math.abs(hz - want) < 0.03)
    assert(Math.abs(fraction - (want - 55) / 825) < 0.00004)
    assert(step > 0)
    assert(audio.some((v) => Math.abs(v) > 0.15))
  }
  const rack = read('examples/duo.rack')
  for (const steal of [true, false]) {
    const machine = new Machine(module, rate, [steal ? rack : rack.replace(' oldest ', ' drop ')])
    const { snapshots, audio, curves } = playPhrase(machine)
    const keys = snapshots.map((s) => s.voices.map((v) => v.key))
    const third = steal ? 'G4' : 'C4'
    assert.deepEqual(keys, [
      ['C4', 'Idle'],
      ['C4', 'E4'],
      [third, 'E4'],
      [third, 'E4'],
      [steal ? 'G4' : 'Idle', 'E4'],
      ['Idle', 'Idle'],
    ])
    assert.deepEqual(
      snapshots[2].voices.map((v) => v.base),
      [0, 3],
    )
    assert.deepEqual(
      snapshots[2].voices[0].cells.map((v) => Math.round(v * 127)),
      steal ? [67, 110, 127] : [60, 96, 127],
    )
    assert.equal(Math.round(snapshots[3].voices[0].cells[2]), steal ? 1 : 0)
    assert.equal(snapshots[4].voices[1].stage, 4)
    assert(snapshots[5].voices.every((v) => v.stage === 0 && v.level === 0))
    assert(curves.every((curve) => curve.some((v) => v > 0.9)))
    assert(audio.some((v) => Math.abs(v) > 0.1))
  }
}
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
  const module = await WebAssembly.compile(fs.readFileSync('dist/' + mode + '.wasm'))
  const engine = new Engine(module)
  reference(module, engine)
  for (const kernel of ['fm5', 'fm1', 'fm32']) {
    const source = read('examples/prism.rack').replace('native fm5,', 'native ' + kernel + ',')
    const m = new Machine(module, rate, [source])
    m.start([], [[0, 0, 1, 1, 60, 96, 0]])
    assert.equal(m.f.rackDrive(-1, -1, 0, 0, 0), 0)
    assert(m.audio().some((v) => Math.abs(v) > 0.02))
    assert.equal(m.parts[1].regs[5].name, 'bell_op2_level')
  }
  workshops(module, engine)
  const bits = engine.build('block:\nret', 48000).binary[5]
  for (const [i, entry] of instructions.entries()) {
    const demo = lesson(engine, entry, bits)
    assert.equal(demo.bytes[0], i, entry.name)
    assert.equal(demo.source[demo.line - 1].trim().split(' ')[0], entry.name)
    const { work, after } = demo.step()
    const cost = { '1 + N': 5, '1 + 6N': 25, '2–50': 4 }[entry.cost] ?? Number(entry.cost)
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
  console.log(
    mode,
    instructions.length,
    'opcodes, declarations, operands, workshops and branch encoding passed',
  )
}
