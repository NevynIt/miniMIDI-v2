// The same standalone Emscripten binary runs in the UI, AudioWorklet and Node tests.
export class Engine {
  constructor(module) {
    const { exports: f } = new WebAssembly.Instance(module, {
      env: { _tzset_js() {} },
      wasi_snapshot_preview1: {
        environ_get: () => 0,
        environ_sizes_get: (a, b) => {
          const dv = new DataView(f.memory.buffer)
          dv.setUint32(a, 0, true)
          dv.setUint32(b, 0, true)
          return 0
        },
      },
    })
    f._initialize()
    this.f = f
    this.bytes = new Uint8Array(f.memory.buffer)
    this.mailbox = f.mailbox()
    const channels = (fn) =>
      Array.from({ length: 8 }, (_, i) => new Float32Array(f.memory.buffer, fn(i), 256))
    this.inputs = channels(f.input)
    this.outputs = channels(f.output)
  }
  string(start) {
    return new TextDecoder().decode(this.bytes.subarray(start, this.bytes.indexOf(0, start)))
  }
  build(source, rate, keep = false) {
    const binary = typeof source !== 'string'
    const bytes = binary ? source : new TextEncoder().encode(source)
    if (bytes.length > 1048576) throw Error('File exceeds 1 MiB')
    this.bytes.set(bytes, this.mailbox)
    const f = this.f,
      n = f.build(bytes.length, +binary, +keep, rate)
    if (!n) throw Error(this.string(f.message()))
    this.binary = this.bytes.slice(f.image(), f.image() + n)
    this.ins = this.binary[6]
    this.outs = this.binary[7]
    return this
  }
  metadata() {
    const f = this.f
    const code = Array.from({ length: f.count() }, (_, pc) => ({
      line: f.line(pc),
      op: this.string(f.opcode(pc)),
    }))
    const listing = this.string(f.listing()),
      regs = [],
      buffers = []
    for (const row of listing.split('\n')) {
      const [type, name, id, lo, hi, initial, unit, cc, curve] = row.split(' ')
      if (['.state', '.index', '.param', '.meter'].includes(type)) {
        regs.push({ type, name, id: +id.slice(1), lo: +lo, hi: +hi, initial: +initial, unit, cc, curve })
      } else if (['.table', '.buffer', '.shared', '.stream'].includes(type))
        buffers.push({ id: +id.slice(1), name, global: type === '.shared' || type === '.stream' })
    }
    for (let i = 0; i < this.ins; i++) buffers.push({ id: 8 + i, name: 'Input ' + i })
    for (let i = 0; i < this.outs; i++) buffers.push({ id: 16 + i, name: 'Output ' + i })
    return { listing, regs, buffers, code }
  }
  snapshot() {
    const size = this.f.before()
    return this.bytes.slice(this.mailbox, this.mailbox + size)
  }
  restore(data) {
    if (data.length > 1048576) throw Error('Snapshot too large')
    this.bytes.set(data, this.mailbox)
    if (!this.f.restore(data.length)) throw Error('Incompatible snapshot')
  }
  view(i) {
    return new Float32Array(this.bytes.buffer, this.f.buffer(i), this.f.length(i))
  }
}

const modules = new Map()
export async function moduleFor(profile) {
  if (!['FIXED16', 'FIXED32', 'FLOAT32', 'FLOAT64'].includes(profile)) throw Error('Unknown profile')
  if (!modules.has(profile))
    modules.set(
      profile,
      fetch(new URL('./' + profile + '.wasm', import.meta.url)).then(async (r) => {
        if (!r.ok) throw Error('Could not load ' + profile + ' audio engine (HTTP ' + r.status + ')')
        return WebAssembly.compile(await r.arrayBuffer())
      }),
    )
  return modules.get(profile)
}
