import { Engine } from './engine.js'
import { codeOffset } from './bytes.js'

export const BLOCK = 128
export const noteOn = (key, velocity = 96, port = 1, ch = 1, frame = 0) => [
  frame,
  0,
  port,
  ch,
  key,
  velocity,
  0,
]
export const noteOff = (key, port = 1, ch = 1, frame = 0) => [frame, 1, port, ch, key, 0, 0]
export const cc = (id, v, port = 0, ch = 0) => [0, 2, port, ch, id, v, 0]
export const control = (def, r, v) => [0, 4, 0, 0, def, r, v]
export const trigger = (h) => [0, 5, 0, 0, h, 0, 0]
export const panic = [0, 6, 0, 0, 0, 0, 0]
export const keyName = (k) =>
  ['C', 'C♯', 'D', 'D♯', 'E', 'F', 'F♯', 'G', 'G♯', 'A', 'A♯', 'B'][k % 12] + (Math.floor(k / 12) - 1)
export const byteHex = (n) => n.toString(16).toUpperCase().padStart(2, '0')
export const shortLength = (s) =>
  s < 128
    ? 0
    : s < 240
      ? s >> 5 === 6
        ? 2
        : 3
      : [0, 2, 3, 2, 0, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1][s - 240] || 0
export function describe(e) {
  const [offset, type, src, ch, a, b, v] = e
  const tag = [
    'On ' + keyName(a) + ' × ' + b,
    'Off ' + keyName(a),
    'CC' + a + ' → ' + b,
    'Disconnect',
    'Part ' + (a + 1) + ' · R' + b + ' → ' + v,
    ['', 'Attack', 'Release', 'Stop'][a],
    'All off',
    'MIDI ' + [v, a, b].slice(0, shortLength(v)).map(byteHex).join(' '),
  ][type]
  return '+' + offset + '  ' + (src ? 'P' + src + ' Ch' + ch + '  ' : '') + tag
}
export class Machine extends Engine {
  constructor(module, rate, packages, inspect = true) {
    super(module)
    this.rate = rate
    const f = this.f
    f.rackInit(rate)
    let count = 0
    for (const src of packages) {
      const binary = typeof src !== 'string'
      const bytes = binary ? src : new TextEncoder().encode(src)
      if (!bytes.length || bytes.length > 1048576) throw Error('Empty or oversized package')
      this.bytes.set(bytes, this.mailbox)
      count = f.rackAdd(bytes.length, +binary)
      if (!count) throw Error(this.string(f.message()))
    }
    if (!count) throw Error('Select at least one package')
    this.count = count
    this.midiParts = Array.from({ length: count }, (_, i) => i).filter((i) => f.midiInfo(i, 1, -1, 2))
    this.inputParts = Array.from({ length: count }, (_, i) => i).filter((i) => f.midiInfo(i, 0, -1, 2))
    if (!inspect) return
    const take = (n) => this.bytes.slice(f.image(), f.image() + n)
    this.image = take(f.rackImage())
    if (this.image.length > 1048576) throw Error('Compiled package exceeds 1 MiB')
    this.source = this.string(f.rackSource())
    const defs = []
    this.parts = Array.from({ length: count }, (_, i) => {
      const info = (k) => f.partInfo(i, k)
      const group = info(0),
        voice = info(1),
        def = info(2)
      if (!defs[def]) {
        const bytes = take(f.partImage(i))
        this.build(bytes, rate)
        const meta = this.metadata()
        meta.bytes = bytes
        const names = (side) =>
          Array.from(meta.listing.matchAll(/^\.(in|out) midi (\w+)$/gm))
            .filter((a) => a[1] === side)
            .map((a) => a[2])
        meta.midiIn = names('in')
        meta.midiOut = names('out')
        if (meta.midiIn.length) meta.buffers.push({ id: 24, name: 'MIDI input words' })
        if (meta.midiOut.length) meta.buffers.push({ id: 25, name: 'MIDI output words' })
        const offset = codeOffset(bytes, meta.code.length)
        for (const [pc, op] of meta.code.entries())
          op.bytes = bytes.slice(offset + 4 * pc, offset + 4 * pc + 4)
        for (const r of meta.regs.filter((r) => r.type === '.param')) {
          r.positions = Array.from({ length: 128 }, (_, j) => f.mapped(r.id, j))
        }
        defs[def] = meta
      }
      const instrument = group >= 0 ? this.string(f.instrumentName(group)) : ''
      const name = this.string(f.partName(i))
      return {
        ...defs[def],
        i,
        group,
        voice,
        def,
        name,
        instrument,
        label: (instrument ? instrument + ' ' + (voice + 1) + ' · ' : '') + name,
        mix: info(3),
        bus: info(10),
        base: info(11),
        channel: info(12),
        port: info(13),
      }
    })
    this.buses = Array.from({ length: 8 }, (_, b) => ({
      id: b,
      length: f.globalLength(b),
      stream: f.isStream(b),
    })).filter((b) => b.length)
    this.snapshot()
  }
  messages(output = 1) {
    const rows = []
    for (const part of output ? this.midiParts : this.inputParts) {
      const field = (row, k) => this.f.midiInfo(part, output, row, k)
      const n = field(-1, 0)
      for (let i = 0; i < n; i++) {
        const a = field(i, 0),
          b = field(i, 1),
          c = field(i, 2),
          original = field(i, 9)
        rows.push({
          part,
          i,
          port: c & 255,
          frame: output ? field(i, 5) : c >> 8,
          step: field(i, 4),
          pc: field(i, 6),
          input: field(i, 7),
          edit: field(i, 8),
          valid: !!field(i, 10),
          original: [original & 255, (original >> 8) & 255, original >> 16].slice(0, b >> 8),
          data: [a & 255, a >> 8, b & 255].slice(0, b >> 8),
        })
      }
      const dropped = field(-1, 1)
      if (dropped) rows.push({ part, dropped })
    }
    return rows
  }
  snapshot() {
    const n = this.f.rackSnapshot()
    if (!n) throw Error('Checkpoint exceeds 1 MiB')
    return this.bytes.slice(this.mailbox, this.mailbox + n)
  }
  restore(data) {
    if (!data || data.length > 1048576) throw Error('Missing checkpoint')
    this.bytes.set(data, this.mailbox)
    if (!this.f.rackRestore(data.length)) throw Error('Incompatible checkpoint')
  }
  rules(stops) {
    this.f.clearBreaks()
    for (const s of stops) this.f.breakpoint(...s)
  }
  start(input, events, n = BLOCK) {
    for (let i = 0; i < 2; i++) {
      const channel = input?.[i] || input?.[0]
      if (channel) this.inputs[i].set(channel)
      else this.inputs[i].fill(0)
    }
    for (const e of events) if (!this.f.rackEvent(...e)) throw Error('Too many events')
    if (!this.f.rackBegin(n)) throw Error('Invalid event, frame or channel')
  }
  get part() {
    return this.f.rackPosition(0)
  }
  get pc() {
    return this.part < 0 ? -1 : this.f.partInfo(this.part, 6)
  }
  get frame() {
    return this.f.rackPosition(1)
  }
  get steps() {
    return this.f.rackPosition(2)
  }
  get writer() {
    return [4, 5, 6, 7].map((i) => this.f.rackPosition(i))
  }
  read(cell) {
    return this.f.readCell(...cell)
  }
  target(part, b, at) {
    if (b >= 0 && this.parts[part].buffers.some((x) => x.id === b && x.global)) part = -1
    return [part, b, at]
  }
  edits(list, stop) {
    for (const edit of list) {
      if (edit.step > stop) break
      this.f.rackDrive(edit.step, -1, 0, 0, 0)
      if (this.steps !== edit.step || !this.f.rackEdit(...edit.args))
        throw Error('Edit cannot be applied at this instruction')
    }
  }
  audio() {
    this.f.rackAudio()
    return this.outputs[0].slice(0, BLOCK)
  }
}
