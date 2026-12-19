// Both the audio thread and the wiring inspector use the same freestanding binary.
export function instantiate(module) {
  const x = new WebAssembly.Instance(module).exports
  x._initialize()
  return x
}
const errors = [
  'OK',
  'Unknown port',
  'Connect an output to an input',
  'Signal types must match',
  'Capacity reached',
  'Invalid insert',
  'No take or invalid tick',
  'Device absent',
  'Tick in progress',
]
function check(code) {
  if (code) throw new Error(errors[code] || 'Unknown engine error')
}
export function configure(x, config) {
  x.pb_edit()
  for (const [a, b, raw] of config.routes) check(x.pb_connect(a, b, +!!raw))
  for (const [p, effects] of Object.entries(config.fx)) {
    for (const { slot, t, v, off } of effects) check(x.pb_insert(+p, slot, t, v, +!!off))
  }
  for (const p of [3, 12, 13, 20]) check(x.pb_online(p, +!config.absent.includes(p)))
  check(x.pb_submit())
  check(x.pb_command(8, config.bpm))
  check(x.pb_command(9, config.tick))
  config.tones.forEach((v, i) => check(x.pb_command(10, i, v)))
  config.steps.forEach((v, i) => check(x.pb_command(13, i, v)))
  check(x.pb_command(15, +config.stereo))
  check(x.pb_command(16, config.snare))
}
export class Renderer {
  constructor(module, emit) {
    this.x = instantiate(module)
    this.emit = emit
    this.cursor = this.cycle = this.listen = 0
    this.volume = 0.65
    this.wave = new Float32Array(512)
    this.out = new Float32Array(this.x.memory.buffer, this.x.pb_render(128), 768)
    this.stats = new Float32Array(
      this.x.memory.buffer,
      this.x.pb_snapshot(),
      17 + 2 * this.x.pb_count(),
    )
  }
  receive(msg) {
    const x = this.x
    try {
      if (msg.config) configure(x, msg.config)
      if (msg.cmd) check(x.pb_command(...msg.cmd))
      if (msg.listen !== undefined) this.listen = msg.listen
      if (msg.volume !== undefined) this.volume = msg.volume
      if (msg.clip) {
        new Float32Array(x.memory.buffer, x.pb_clip(), msg.clip.length).set(msg.clip)
        check(x.pb_command(11, msg.clip.length))
      }
    } catch (e) {
      this.emit({ error: e.message })
    }
  }
  process(left, right, at = 0) {
    this.x.pb_render(128)
    const offset = this.listen * 256
    for (let i = 0; i < 128; i++) {
      // Monitor protection is downstream of all six unbounded signal taps.
      const l = this.out[offset + i],
        r = this.out[offset + 128 + i]
      left[at + i] = Math.max(-1, Math.min(1, l)) * this.volume
      right[at + i] = Math.max(-1, Math.min(1, r)) * this.volume
      if (!(i % 8)) {
        const pos = (this.cycle % 16) * 16 + (i >> 3)
        this.wave[pos] = l
        this.wave[256 + pos] = r
      }
    }
    if (++this.cycle % 16 === 0) this.report()
  }
  report() {
    const x = this.x,
      count = x.pb_total() >>> 0,
      n = Math.min(512, (count - this.cursor) >>> 0)
    this.cursor = count
    const events = n ? new Uint32Array(x.memory.buffer, x.pb_log(count - n, n), 6 * n).slice() : null
    x.pb_snapshot()
    this.emit({ stats: this.stats.slice(), wave: this.wave.slice(), events })
  }
}
