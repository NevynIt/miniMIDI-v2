import { execFileSync } from 'node:child_process'
import fs from 'node:fs'
import assert from 'node:assert/strict'
import { Machine, noteOn, noteOff, cc, shortLength } from '../web/machine.js'
import { generate } from '../web/audio.js'
import { Tape, PERIOD } from '../web/tape.js'

const read = (name) => fs.readFileSync('examples/' + name + '.rack', 'utf8')
function tick(machine, events = [], input = []) {
  machine.start(input, events)
  assert.equal(machine.f.rackDrive(-1, -1, 0, 0, 1), 0)
  return machine.messages()
}
const notes = (messages) =>
  messages.map((e) => {
    assert(e.valid)
    return e.data[0] === 144 && e.data[2] ? e.data[1] : -e.data[1]
  })
for (const profile of ['FLOAT32', 'FIXED16', 'FLOAT64', 'FIXED32']) {
  const wasm = await WebAssembly.compile(fs.readFileSync('dist/' + profile + '.wasm'))
  const machine = (src) => new Machine(wasm, 48000, [src])
  const filter = machine(read('harmony'))
  const copy = machine(filter.image)
  const score = [
    [noteOn(60)],
    [],
    [noteOn(67)],
    [cc(1, 127, 1, 1)],
    [noteOff(60)],
    [noteOff(67)],
    [noteOn(60), noteOff(60), noteOn(60)],
  ]
  const expected = [
    [62, 66, 69],
    [],
    [73, 76],
    [-66, 65, -73, 72],
    [-62, -65],
    [-69, -72, -76],
    [62, 65, 69, -62, -65, -69, 62, 65, 69],
  ]
  const blocks = score.map((events, i) => {
    const state = i % PERIOD === 0 ? filter.snapshot() : null
    const midi = tick(filter, events)
    assert.deepEqual(notes(midi), expected[i])
    return { state, events, midi, lanes: [], input: [], audio: filter.audio() }
  })
  const native = execFileSync('build-' + profile + '/msp_tests', ['--trace'], { encoding: 'utf8' })
    .trim()
    .split('\n')
  for (const [i, block] of blocks.entries()) {
    const trace = [
      block.midi.length,
      ...block.midi.flatMap((e) => [...e.data, e.step, e.pc]),
      ...new Uint32Array(block.audio.buffer),
    ]
    assert.deepEqual(
      trace,
      native[i].split(' ').map(Number),
      'Native/WASM event or audio mismatch in tick ' + i,
    )
  }
  const tape = new Tape(copy, blocks)
  for (const [i, b] of blocks.entries()) {
    tape.seek(i)
    assert.deepEqual(copy.messages(), b.midi)
    assert.deepEqual(copy.audio(), b.audio)
    for (const [j, entry] of b.midi.entries()) {
      tape.seek(i, entry.step)
      assert.equal(copy.pc, entry.pc)
      assert.equal(copy.messages().length, j)
      assert.match(copy.parts[entry.part].code[entry.pc].op, /^emit /)
      tape.run('op', 1)
      assert.deepEqual(copy.messages()[j], entry)
      const writer = tape.lastWriter([entry.part, 25, j * 4])
      assert.equal(writer.step, entry.step)
    }
  }
  tape.seek(0)
  const root = tape.lastWriter([-1, 3, 0])
  assert.equal(root.part, 0)
  assert.equal(root.step, blocks[0].midi[0].step)
  tape.forkEvent(0, noteOn(61, 74, 1, 1, 77))
  tape.audio(filter)
  assert.deepEqual(notes(tape.messagesAt(0)), [63, 67, 70])
  assert.deepEqual(notes(tape.messagesAt(2)), [69, 73, 76])
  assert.equal(tape.eventsAt()[0][0], 77)
  assert.equal(blocks[0].events[0][4], 60)
  tape.select(0)
  tape.seek(0)
  assert.deepEqual(copy.messages(), blocks[0].midi)

  const strum = machine(read('strum'))
  const beat = noteOn(60, 112, 2)
  assert.deepEqual(tick(strum, [noteOn(60), noteOn(64), noteOn(67)]), [])
  assert.deepEqual(notes(tick(strum, [beat])), [60, 64, 67])
  assert.deepEqual(tick(strum, [noteOff(64), noteOn(63)]), [])
  assert.deepEqual(notes(tick(strum, [noteOff(60, 2)])), [-60, -64, -67])
  assert.deepEqual(notes(tick(strum, [beat])), [60, 63, 67])

  const vocal = machine(read('vocal'))
  assert.deepEqual(tick(vocal, [noteOn(60)]), [])
  const hit = new Float32Array(128)
  hit[30] = 0.8
  const emitted = tick(vocal, [], [hit])
  assert.equal(emitted[0].data[1], 36)
  assert.equal(emitted[0].frame, 30)
  assert.equal(emitted[1].port, 2)
  assert.equal(emitted[1].data[1], 74)
  assert(vocal.audio().some((x) => x !== 0))

  // Exercise Studio's actual syllables. A single-sample test misses chatter as the voice fades.
  for (const rate of [32000, 44100, 48000, 96000]) {
    const demo = new Machine(wasm, rate, [read('vocal')])
    const voice = generate('voice', rate)
    const result = [],
      peaks = [0, 0]
    for (let i = 0; i < Math.ceil((0.99 * rate) / 128); i++) {
      const events = i === 0 ? [noteOn(60)] : i === Math.floor((0.88 * rate) / 128) ? [noteOff(60)] : []
      for (const row of tick(
        demo,
        events,
        voice.map((c) => c.subarray(i * 128, i * 128 + 128)),
      )) {
        if (row.port === 1) result.push(row)
        if (row.port === 2) {
          const k = +(i * 128 >= rate / 2)
          peaks[k] = Math.max(peaks[k], row.data[2])
        }
      }
    }
    assert.deepEqual(notes(result), [36, -36, 36, -36])
    assert(peaks[1] > peaks[0] && peaks[0] > 10)
  }
  const thru = machine(
    '@part Pass - mute\n.in midi keys\n.out midi all\n.group m auto midi\nblock:\n each m,*\n emit all,m\n end\n ret',
  )
  for (let status = 128; status <= 255; status++) {
    const n = shortLength(status)
    if (!n) continue
    const data = [status, n > 1 ? 127 : 0, 0]
    const [out] = tick(thru, [[127, 7, 1, 1, data[1], 0, status]])
    assert(out.valid)
    assert.deepEqual(out.data, data.slice(0, n))
    assert.equal(thru.read([0, 24, 2]), (127 << 8) | 1)
    assert.equal(thru.read([0, 25, 2]), (127 << 8) | 1)
  }
  console.log(profile, 'MIDI bytes, two players, attack origins, forks and audio passed')
}
