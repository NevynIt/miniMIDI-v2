import { BLOCK } from './machine.js'

export const LIMIT = 16 * 1024 * 1024
export const PERIOD = 16
export const blockSize = (b) =>
  512 +
  b.events.length * 128 +
  (b.midi?.length || 0) * 384 +
  (b.state?.length || 0) +
  b.input.length * BLOCK * 4 +
  (b.audio?.byteLength || 0) +
  b.lanes.length * 16
export function append(blocks, b, seconds, rate) {
  const max = (Math.min(30, Math.max(0.05, seconds)) * rate) / BLOCK
  blocks.push(b)
  blocks.bytes = (blocks.bytes || 0) + blockSize(b)
  while (blocks.length > max || blocks.bytes > LIMIT) {
    const next = blocks.findIndex((r, i) => i > 0 && r.state)
    if (next < 0) {
      if (blocks.bytes > LIMIT) throw Error('Checkpoint interval exceeds capture memory')
      break
    }
    for (const old of blocks.splice(0, next)) blocks.bytes -= blockSize(old)
  }
}
export function beginBranch() {
  return {
    edits: [],
    midi: new Map(),
    stateBytes: 0,
    checkpoints: new Map(),
    audio: new Map(),
    lanes: new Map(),
  }
}
// Branches reference immutable input and original checkpoints. Only edited
// continuations need their own checkpoints and audio, which can be evicted.
export class Tape {
  constructor(machine, blocks, watches = []) {
    this.m = machine
    this.blocks = blocks
    this.watches = watches
    this.branches = [beginBranch()]
    this.selected = 0
    this.index = -1
    this.status = 0
    this.bytes = blocks.reduce((n, b) => n + blockSize(b), 0)
    if (!blocks[0]?.state || this.bytes > LIMIT)
      throw Error('Recording has no starting state or is too large')
  }
  get branch() {
    return this.branches[this.selected]
  }
  get block() {
    return this.blocks[this.index]
  }
  get edits() {
    return this.branch.edits.filter((e) => e.i === this.index && e.event == null)
  }
  eventsAt(i = this.index) {
    const events = this.blocks[i].events
    const changes = this.branch.edits.filter((e) => e.i === i && e.event != null)
    if (!changes.length) return events
    const next = events.slice()
    for (const edit of changes) next[edit.event] = edit.data
    return next.sort((a, b) => a[0] - b[0])
  }
  forkEvent(event, data) {
    const i = this.index
    if (!this.blocks[i].events[event]) throw Error('Missing input event')
    const edits = this.branch.edits.filter((e) => e.i < i || (e.i === i && e.event != null))
    if (this.branches.length >= 4 || this.used + 256 * (edits.length + 1) > LIMIT)
      throw Error('Discard an edited history to make room')
    const b = beginBranch()
    b.edits = [...edits, { i, event, data, step: 0 }]
    this.branches.push(b)
    this.selected = this.branches.length - 1
    this.seek(i)
  }
  messagesAt(i = this.index, branch = this.branch) {
    if (i >= (branch.edits[0]?.i ?? Infinity)) return branch.midi.get(i) || []
    return this.blocks[i].midi || []
  }
  get cursor() {
    return this.index * BLOCK + this.m.frame
  }
  get end() {
    return this.blocks.length * BLOCK
  }
  get used() {
    return (
      this.bytes +
      this.branches.reduce(
        (n, b) =>
          n +
          b.edits.length * 256 +
          b.midi.size * 96 +
          b.audio.size * (BLOCK * 4 + 240 + this.watches.length * 16) +
          b.stateBytes +
          128 * b.checkpoints.size,
        0,
      )
    )
  }
  trim() {
    for (const b of this.branches) {
      if (this.used <= LIMIT) break
      b.checkpoints.clear()
      b.stateBytes = 0
      b.lanes.clear()
      b.midi.clear()
      b.audio.clear()
    }
  }
  head(i) {
    const first = this.branch.edits[0]?.i ?? Infinity
    return i <= first ? this.blocks[i].state : this.branch.checkpoints.get(i)
  }
  open(i) {
    const b = this.blocks[i]
    this.index = i
    this.startState = this.m.snapshot()
    if (i % PERIOD === 0 && !this.head(i)) {
      this.branch.checkpoints.set(i, this.startState)
      this.branch.stateBytes += this.startState.length
      this.trim()
    }
    this.m.start(b.input, this.eventsAt(i))
    this.applied = 0
    this.status = 1
  }
  finish() {
    if (!this.selected || this.index < (this.branch.edits[0]?.i ?? Infinity)) return
    if (this.m.midiParts.length) {
      const list = this.m.messages()
      this.branch.stateBytes += 384 * (list.length - (this.branch.midi.get(this.index)?.length || 0))
      if (list.length) this.branch.midi.set(this.index, list)
      else this.branch.midi.delete(this.index)
    }
    this.branch.audio.set(this.index, this.m.audio())
    this.branch.lanes.set(
      this.index,
      this.watches.map((w) => this.m.read(w.cell)),
    )
    this.trim()
  }
  // Always reapply edits before the next instruction at the same stop.
  drive(steps = -1, frames = -1, armed = false, skip = false, live = false) {
    const edits = this.edits,
      m = this.m
    while (this.applied < edits.length) {
      const edit = edits[this.applied]
      if (steps >= 0 && steps < edit.step) break
      if (m.steps < edit.step) {
        this.status = m.f.rackDrive(edit.step, frames, +armed, +skip, +live)
        if (this.status >= 2 || m.steps < edit.step) return this.status
        skip = false
      }
      if (!m.f.rackEdit(...edit.args)) throw Error('Invalid edit')
      this.applied++
    }
    this.status = m.f.rackDrive(steps, frames, +armed, +skip, +live)
    if (!this.status) this.finish()
    return this.status
  }
  seek(i, step = -1, frame = -1) {
    i = Math.max(0, Math.min(this.blocks.length - 1, Math.trunc(i)))
    let k = i
    while (k > 0 && !this.head(k)) k--
    this.m.restore(this.head(k))
    for (; k <= i; k++) {
      this.open(k)
      if (k === i) return this.drive(step, frame)
      // Earlier blocks ran in Live. A disabled part must not prevent seeking
      // past its fault to inspect the surviving voices.
      this.drive(-1, -1, false, false, true)
    }
  }
  sample(n) {
    n = Math.max(0, Math.min(this.end, Math.floor(n)))
    if (n === this.end) return this.seek(this.blocks.length - 1)
    return this.seek(Math.floor(n / BLOCK), -1, n % BLOCK)
  }
  run(unit, n) {
    let remaining = n,
      skip = this.status === 2
    if (this.status === 4) return
    while (remaining > 0) {
      if (this.m.part < 0 && this.m.frame === BLOCK) {
        if (this.index + 1 >= this.blocks.length) {
          this.status = 0
          break
        }
        this.open(this.index + 1)
      }
      const start = this.m.steps,
        frame = this.m.frame
      if (
        this.drive(
          unit === 'op' ? start + remaining : -1,
          unit === 'cycle' ? frame + remaining : -1,
          true,
          skip,
        ) >= 2
      )
        break
      skip = false
      remaining -= unit === 'op' ? this.m.steps - start : unit === 'cycle' ? this.m.frame - frame : 1
      if (this.m.part >= 0) break
    }
  }
  back() {
    if (this.m.steps > 0) return this.seek(this.index, this.m.steps - 1)
    if (this.index > 0) {
      this.seek(this.index - 1)
      if (this.m.steps > 0) this.seek(this.index, this.m.steps - 1)
    }
  }
  fork(args) {
    if (this.status === 4 || this.m.part < 0) throw Error('Step back to a running instruction first')
    const edits = this.edits
    const saved = this.branch.edits.filter(
      (e) => e.i < this.index || (e.i === this.index && e.step <= this.m.steps),
    )
    if (this.branches.length >= 4) throw Error('Four histories retained. Remove an edited branch first.')
    if (this.used + 256 * (saved.length + 1) > LIMIT) throw Error('History memory full')
    if (!this.m.f.rackEdit(...args)) throw Error('Use a writable cell and a value in range')
    const b = beginBranch()
    b.edits = [...saved, { i: this.index, step: this.m.steps, args }]
    this.branches.push(b)
    this.selected = this.branches.length - 1
    this.applied = edits.filter((e) => e.step <= this.m.steps).length + 1
    this.status = 1
  }
  select(i) {
    this.selected = i
    this.seek(this.index, -1, this.m.frame)
  }
  // Walk only as far back as the most recent writer. A repeated store is a write.
  lastWriter(cell) {
    const m = this.m,
      i = this.index,
      s = m.steps
    m.f.follow(...cell)
    let match
    try {
      for (let j = i; j >= 0; j--) {
        this.seek(j, j === i ? s : -1)
        const [step, part, pc, event] = m.writer
        const edit = this.edits
          .filter((e) => e.step <= m.steps && e.args.slice(0, 3).every((v, k) => v === cell[k]))
          .at(-1)
        if (edit && edit.step > step) {
          match = { j, step: edit.step, edit: true }
          break
        }
        if (step >= 0) {
          match = { j, step, part, pc, event }
          break
        }
      }
    } finally {
      m.f.follow(-2, -1, 0)
      if (match) this.seek(match.j, match.step)
      else this.seek(i, s)
    }
    return match
  }
  audio(copy, branch = this.selected) {
    const t = new Tape(copy, this.blocks, this.watches)
    // Populate the same bounded continuation cache used by the trace lanes.
    t.branches = this.branches
    t.selected = branch
    const channels = [new Float32Array(t.end), new Float32Array(t.end)]
    copy.restore(t.blocks[0].state)
    for (let i = 0; i < t.blocks.length; i++) {
      t.open(i)
      t.drive(-1, -1, false, false, true)
      copy.f.rackAudio()
      for (let c = 0; c < 2; c++) channels[c].set(copy.outputs[c].subarray(0, BLOCK), i * BLOCK)
    }
    return channels
  }
  resume() {
    return {
      state: this.startState,
      events: this.eventsAt(),
      input: this.block.input,
      steps: this.m.steps,
      idleFrame: this.m.part < 0 ? this.m.frame : -1,
      edits: this.edits.slice(0, this.applied),
    }
  }
}
