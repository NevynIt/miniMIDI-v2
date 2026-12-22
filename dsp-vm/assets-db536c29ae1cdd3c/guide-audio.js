// Both chapters render the same files that the editors open.
import { BLOCK, noteOn, noteOff, keyName } from './machine.js'

export const rate = 48000
// Sonify the actual values, including indirect register targets. Compress
// the range so the same scale covers fractions and 32-bit phase counters.
export function stepNotes(demo) {
  const { after } = demo.step()
  const pairs = demo.before.flatMap((v, i) => [v, after[i]])
  const stride = 12000
  const samples = new Float32Array(pairs.length * stride)
  pairs.forEach((value, i) => {
    const n = value === 'unset' ? -1 : Number(String(value).replace(/^R/, ''))
    const pitch = Math.sign(n) * Math.round(4 * Math.log2(1 + Math.log2(1 + Math.abs(n) * 8)))
    const step = 2 * Math.PI * 220 * 2 ** (pitch / 12) / rate
    for (let j = 0; j < stride; j++) {
      const envelope = Math.min(1, j / 90, (stride - 1 - j) / 400) * Math.exp(-j / 4700)
      samples[stride * i + j] = envelope * (0.32 * Math.sin(step * j) + 0.06 * Math.sin(2 * step * j))
    }
  })
  return samples
}
export const phrase = [noteOn(60, 96), noteOn(64, 80), noteOn(67, 110), noteOff(60), noteOff(64), noteOff(67)]
export function tone(engine, position, blocks = 6) {
  const { f } = engine
  if (position === null) f.control(12, 220)
  else f.midi(74, position)
  const audio = new Float32Array(BLOCK * blocks)
  for (let i = 0; i < blocks; i++) {
    if (f.render(BLOCK, 6, -1) < 0) throw Error(engine.string(f.fault()))
    audio.set(engine.outputs[0].subarray(0, BLOCK), i * BLOCK)
  }
  const hz = f.value(12),
    low = f.mapped(12, 0),
    high = f.mapped(12, 127)
  return { audio, hz, step: f.raw(1), fraction: (hz - low) / (high - low) }
}

export function playPhrase(machine) {
  const stride = 96,
    blocks = phrase.length * stride
  const audio = new Float32Array(blocks * BLOCK),
    snapshots = []
  const curves = [[], []]
  for (let i = 0; i < blocks; i++) {
    const index = Math.floor(i / stride)
    machine.start([], i % stride === 0 ? [phrase[index]] : [])
    if (machine.f.rackDrive(-1, -1, 0, 0, 0) !== 0) throw Error('Voice example failed at block ' + i)
    audio.set(machine.audio(), i * BLOCK)
    curves.forEach((levels, v) => levels.push(machine.read([v, -1, 4])))
    // Ten milliseconds into each event, except for the final release.
    if (index === phrase.length - 1 ? i === blocks - 1 : i % stride === 3) {
      const voices = curves.map((levels, v) => {
        const mode = machine.f.partInfo(v, 4)
        const base = machine.f.partInfo(v, 11)
        return {
          key: mode ? keyName(machine.f.partInfo(v, 5)) : 'Idle',
          stage: machine.read([v, -1, 5]),
          level: levels.at(-1),
          base,
          cells: [0, 1, 2].map((k) => machine.read([-1, 3, base + k])),
        }
      })
      snapshots.push({ voices, position: (i + 1) / blocks, ms: Math.round(((i + 1) * BLOCK * 1000) / rate) })
    }
  }
  return { audio, snapshots, curves }
}
