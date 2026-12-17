import fs from 'node:fs'
import assert from 'node:assert/strict'
import { Machine, noteOn, noteOff, cc, BLOCK } from '../web/machine.js'
import { Tape, append, PERIOD, LIMIT } from '../web/tape.js'
import { spectrum } from '../web/audio.js'

const read = (n) => fs.readFileSync('examples/' + n + '.rack', 'utf8')
const source = read('ensemble')
for (const hz of [46.875, 440, 8000]) {
  const bins = spectrum(
    Float32Array.from({ length: 8192 }, (_, i) => 0.5 * Math.sin((Math.PI * 2 * hz * i) / 48000)),
  )
  const peak = Math.max(...bins)
  assert(Math.abs((bins.indexOf(peak) * 48000) / 8192 - hz) < 3)
  assert(peak > -7.6 && peak < -5.9)
}
assert(spectrum(new Float32Array(8192)).every(Number.isFinite))
function render(engine, n, armed, period = PERIOD, window = 5) {
  const blocks = [],
    lanes = [
      [1, -1, 6],
      [-1, 2, 0],
    ]
  let sum = 0
  for (let i = 0; i < n; i++) {
    const events = []
    if (i % 128 === 0) for (let k = 0; k < 6; k++) events.push(noteOn(55 + k, 100, 1, 1, k + 3))
    if (i % 128 === 90) for (let k = 0; k < 6; k++) events.push(noteOff(55 + k))
    if (i % 23 === 0) events.unshift(cc(74, i % 128))
    const b = { input: [], events, state: armed && i % period === 0 ? engine.snapshot() : null }
    engine.start(b.input, b.events)
    assert.equal(engine.f.rackDrive(-1, -1, 0, 0, 1), 0)
    const audio = engine.audio()
    sum += Math.abs(audio[42])
    if (armed) append(blocks, { ...b, audio, lanes: lanes.map((c) => engine.read(c)) }, window, engine.rate)
  }
  assert(sum > 0)
  return { sum, blocks }
}
for (const profile of ['FLOAT32', 'FIXED16', 'FLOAT64', 'FIXED32']) {
  const module = await WebAssembly.compile(fs.readFileSync('dist/' + profile + '.wasm'))
  const engine = new Machine(module, 48000, [source])
  const m = new Machine(module, 48000, [engine.image])
  const cmp = render(engine, 130, true)
  const t = new Tape(m, cmp.blocks)
  t.seek(0, 0)
  t.run('cycle', 32)
  assert.equal(t.cursor, 32)
  t.run('block', 2)
  assert.equal(t.cursor, 256)
  for (const i of [63, 23, 75, 129, 111, 12, 100, 0]) {
    t.seek(i)
    assert.deepEqual(t.block.audio, m.audio())
    for (const [j, c] of [
      [0, [1, -1, 6]],
      [1, [-1, 2, 0]],
    ])
      assert.equal(m.read(c), t.block.lanes[j])
  }
  t.sample(64)
  const h = t.lastWriter([-1, 2, 0])
  assert.equal(h.part, 0)
  assert.equal(m.pc, 6)
  const step = m.steps
  t.fork([0, -1, 66, 0.125, 0])
  t.seek(0, step + 1)
  assert.equal(m.read([-1, 2, 0]), 0.125)
  t.seek(0)
  assert.notDeepEqual(t.block.audio, m.audio())
  t.select(0)
  assert.deepEqual(t.block.audio, m.audio())
  for (let i = 0; i < 2; i++) {
    t.seek(1, 8)
    t.fork([1, -1, 5, 0.3, 0])
  }
  assert.throws(() => t.fork([1, -1, 5, 0.27, 0]))
  t.select(0)
  m.rules([[0, -1, 12, 6, 5, 0]])
  t.seek(0, 0)
  t.run('block', 1)
  assert.equal(t.status, 2)
  assert.equal(m.pc, 6)
  t.run('op', 1)
  assert.equal(m.pc, 7)
  // The host can inspect a live recording after a part has disabled itself.
  const crash = new Machine(module, 48000, ['@part Lost - mute\nsample:\njmp sample\n', read('modulator')])
  const captured = []
  for (let i = 0; i < 2; i++) {
    const state = i === 0 ? crash.snapshot() : null
    crash.start([], [])
    assert.equal(crash.f.rackDrive(-1, -1, 0, 0, 1), 0)
    captured.push({ state, input: [], events: [], audio: crash.audio(), lanes: [] })
  }
  const replay = new Tape(crash, captured)
  assert.equal(replay.seek(0), 4)
  assert.equal(replay.seek(1), 0)
  assert.equal(crash.f.partInfo(0, 4), -1)
  assert.equal(crash.f.partInfo(1, 4), 1)
  // Repeated CC messages and fine values survive a checkpoint at other rates.
  for (const rate of [44100, 48000, 96000]) {
    const pluck = new Machine(module, rate, [read('keys')])
    let previous = 0
    const history = []
    for (let i = 0; i < 128; i++) {
      const state = i % PERIOD === 0 ? pluck.snapshot() : null
      const events = i ? [cc(71, i)] : [cc(71, 0), noteOn(60)]
      pluck.start([], events)
      assert.equal(pluck.f.rackDrive(-1, -1, 0, 0, 1), 0)
      const v = pluck.read([0, -1, 13]),
        factor = pluck.f.partFactor(0, 13)
      assert.equal(v, pluck.read([5, -1, 13]))
      assert(v > previous && Math.abs(v - 0.05 * 200 ** (i / 127)) < 0.0004)
      assert(Math.abs(Math.log(0.001) / (rate * Math.log(factor)) / v - 1) < 0.01)
      previous = v
      history.push({ state, input: [], events, audio: pluck.audio(), lanes: [v] })
    }
    const test = new Tape(pluck, history)
    for (let i = 127; i >= 0; i--) {
      test.seek(i)
      assert.equal(test.block.lanes[0], pluck.read([0, -1, 13]))
      assert.deepEqual(test.block.audio, pluck.audio())
    }
    pluck.start([], [[0, 4, 0, 0, 0, 13, 2.34567]])
    pluck.f.rackDrive(-1, -1, 0, 0, 1)
    const v = pluck.read([0, -1, 13]),
      snap = pluck.snapshot()
    pluck.start([], [cc(71, 65)])
    pluck.f.rackDrive(-1, -1, 0, 0, 1)
    pluck.restore(snap)
    assert.equal(pluck.read([0, -1, 13]), v)
    assert(Math.abs(v - 2.34567) < 0.0004)
  }
  const multi = new Machine(module, 48000, [source, source])
  const duplicate = new Machine(module, 48000, [multi.image])
  assert.equal(duplicate.count, 14)
  const v = new Machine(module, 48000, [read('track')])
  const x = new Float32Array(BLOCK)
  x[0] = 1
  v.start([x], [])
  v.f.rackDrive(-1, -1, 0, 0, 0)
  assert(Math.max(...v.audio()) > 0)
  console.log(profile, 'replay, controls, branches, cycle stepping, track and packaging passed')
  if (profile === 'FLOAT32' && process.argv.includes('--measure')) {
    // Compare checkpoint intervals on the same input and build with rotated order.
    const options = [0, 1, 16, 64],
      timings = options.map(() => []),
      latency = options.map(() => []),
      bytes = []
    const base = new Machine(module, 48000, [source])
    const fresh = base.snapshot()
    let sum
    for (let trial = -1; trial < 7; trial++)
      for (let k = 0; k < 4; k++) {
        const side = (trial + k + 4) % 4
        m.restore(fresh)
        m.rules([])
        const start = performance.now()
        const run = render(m, 375, side > 0, options[side])
        const time = performance.now() - start
        if (sum === undefined) sum = run.sum
        assert.equal(run.sum, sum)
        if (trial >= 0) timings[side].push(time)
        if (!side) continue
        const trace = new Tape(m, run.blocks)
        assert(trace.used <= LIMIT)
        bytes[side] = trace.used
        for (const i of [295, 176, 77, 128, 353, 163, 315, 201, 187, 309]) {
          const before = performance.now()
          trace.seek(i)
          if (trial >= 0) latency[side].push(performance.now() - before)
          assert.deepEqual(trace.block.audio, m.audio())
        }
      }
    const stats = (a) => {
      a.sort((x, y) => x - y)
      return [a[a.length >> 1], a[0], a.at(-1)].map((n) => n?.toFixed(3))
    }
    options.forEach((v, i) =>
      console.log(v, 'ms second', stats(timings[i]), 'seek ms', stats(latency[i]), 'bytes', bytes[i]),
    )
    m.restore(fresh)
    const recording = render(m, 375, true)
    const history = new Tape(m, recording.blocks, [{ cell: [1, -1, 6] }, { cell: [-1, 2, 0] }])
    for (const speed of [0.5, 2, 9]) {
      history.selected = 0
      history.seek(0, 0)
      history.fork([0, -1, 12, speed, 0])
      history.seek(374)
    }
    assert(history.used < LIMIT && history.branches.length === 4)
    const switches = [],
      compares = []
    for (let i = 0; i < 32; i++) {
      const before = performance.now()
      history.select(i % 4)
      switches.push(performance.now() - before)
    }
    for (let i = 0; i < 8; i++) {
      const before = performance.now()
      const a = history.audio(base, 0),
        b = history.audio(base, 1 + (i % 3))
      let peak = 0
      for (let j = 0; j < a[0].length; j++)
        for (let c = 0; c < 2; c++) peak = Math.max(peak, Math.abs(a[c][j] - b[c][j]))
      if (i) compares.push(performance.now() - before)
      assert(peak > 0)
      assert.deepEqual(a[0].subarray(-BLOCK), recording.blocks.at(-1).audio)
    }
    console.log(
      'four histories',
      history.used,
      'bytes, switch ms',
      stats(switches),
      'compare ms',
      stats(compares),
    )
  }
}
