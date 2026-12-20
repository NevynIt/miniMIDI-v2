import { valid, attack } from '../web/three/ports.js'
import { pitches } from '../web/three/phrase.js'

export const roles = ['A', 'B', 'C']
export const faults = ['clean', 'slow', 'drop', 'restartC', 'restartB', 'stale']
export const frames = 32, rate = 48000, slots = 7500
const bytes = 1024, depth = 8

// Only these six copies per slot cross address spaces. The TX rings belong to
// the bus, so replacing a board never erases a block already handed off.
function boot(module, id, lead, fault, tabs, queue, block) {
  const api = new WebAssembly.Instance(module).exports
  api._initialize()
  api.start(id, lead, faults.indexOf(fault), tabs, queue, block)
  const heap = api.memory.buffer
  return {
    api,
    left: new Uint8Array(heap, api.inputs(), bytes),
    right: new Uint8Array(heap, api.inputs() + bytes, bytes),
    tx: new Uint8Array(heap, api.output(), bytes),
    taps: new Int16Array(heap, api.capture(), frames * 4),
    mix: new Int16Array(heap, api.selected(), frames),
    midi: new Uint8Array(heap, api.messages(), 8 * 4)
  }
}

function counters() {
  return {
    misses: 0, faults: 0, peakJob: 0, peakLag: 0, starts: 1,
    bad: new Uint8Array(slots), late: new Uint8Array(slots),
    lag: new Uint16Array(slots), held: new Uint8Array(slots),
    missedBy: new Uint16Array(slots), badBy: new Uint16Array(slots)
  }
}

function readBoard(board, api, k) {
  const rejected = board.bad[k] = api.rejected()
  board.held[k] = api.held()
  board.lag[k] = api.lag() // sixths of a microsecond
  board.late[k] = api.late()
  board.misses += board.late[k]
  board.faults += (rejected & 1) + ((rejected >> 1) & 1) + ((rejected >> 2) & 1)
  board.missedBy[k] = board.misses
  board.badBy[k] = board.faults
  board.peakJob = Math.max(board.peakJob, api.service())
  board.peakLag = Math.max(board.peakLag, board.lag[k])
}

export function simulate(module, {lead = 2, fault = 'clean', tabs = false, queue = [0,0,0], block = 0} = {}) {
  if (![1,2,3].includes(lead) || !faults.includes(fault) || typeof tabs !== 'boolean' ||
      ![0,360,600].includes(block) || !Array.isArray(queue) || queue.length !== 3 ||
      !queue.every(q => Number.isInteger(q) && q >= 0 && q <= 1800)) throw new RangeError('Bad model settings')
  const create = id => boot(module, id, lead, fault, tabs, queue[id], block)
  const peers = [0, 1, 2].map(create)
  const lanes = peers.map(() => Array.from({length:depth}, () => new Uint8Array(bytes)))
  const boards = peers.map(counters)
  const [a] = peers
  if (new Set(peers.map(p => p.api.memory)).size !== 3 || a.api.fixtureSlots() !== slots)
    throw Error('Expected three independent address spaces and the R02 timeline')
  const hop = lead + 1
  const cut = a.api.cutSlot(), grant = a.api.grantSlot(), back = a.api.returnSlot(), wet = a.api.wetSlot()
  const restart = fault === 'restartB' ? 1 : ['restartC','stale'].includes(fault) ? 2 : 0
  const pcm = new Int16Array(slots * frames * 4)
  const mix = new Int16Array(slots * frames)
  const direct = new Uint8Array(slots)
  const epoch = new Uint8Array(slots)
  const played = [], bySlot = new Map(), feedback = []
  const lights = new Uint8Array(slots * 40)
  const events = []
  const receipts = [new Int16Array(slots).fill(-1), new Int16Array(slots).fill(-1)]
  for (let id = 0; id < 3; id++) {
    for (let k = 0; k < hop; k++) {
      peers[id].api.prime(k)
      lanes[id][k].set(peers[id].tx)
    }
  }
  for (let k = 0; k < slots; k++) {
    const target = k + hop
    if (restart && target === cut) {
      peers[restart] = create(restart)
      boards[restart].starts++
      events.push([k, roles[restart], 'New instance', 'First withdrawn slot ' + cut])
    }
    for (let id = 0; id < 3; id++) {
      const p = peers[id]
      p.left.set(lanes[(id + 1) % 3][k % depth])
      p.right.set(lanes[(id + 2) % 3][k % depth])
      if (p.api.step(k)) lanes[id][target % depth].set(p.tx)
      readBoard(boards[id], p.api, k)
    }
    pcm.set(a.taps, k * frames * 4)
    mix.set(a.mix, k * frames)
    direct[k] = a.api.dry()
    if (restart) {
      const ok = !(boards[0].bad[k] & (1 << restart))
      epoch[k] = ok ? (k >= back ? 2 : 1) : 0
      if (k === grant) events.push([k, 'A', 'Epoch grant', peers[restart].api.assigned() ? 'Accepted' : 'Rejected or absent'])
      if (k && epoch[k] !== epoch[k-1]) events.push([k, roles[restart], 'Link', epoch[k] ? 'Epoch ' + epoch[k] : 'Missing'])
    }
    if (fault === 'drop' && k === (tabs ? 1140 : 1490)) events.push([k,'A','Loss','D0 release batch'])
    if (k && direct[k] !== direct[k-1]) events.push([k,'A','Return',direct[k] ? 'Aligned dry' : 'Wet'])
    for (let id = 0; id < 3; id++) {
      if (boards[id].late[k] && !boards[id].late[k-1])
        events.push([k, roles[id], 'Late send', 'Missed slot ' + target])
    }
    const b = peers[1]
    if (b.api.count()) {
      const batch = []
      for (let i = 0; i < b.api.count(); i++) {
        const msg = Array.from(b.midi.subarray(i*4+1, i*4+4))
        if (!valid('play', msg)) throw Error('Invalid B note')
        played.push([k, k * frames, i, ...msg])
        batch.push(msg)
        events.push([k,'B',attack(msg) ? 'Note on' : 'Note off',msg[1] + ' · velocity ' + msg[2]])
      }
      bySlot.set(k, batch)
    }
    // C returns aggregate receipts only. The visualizer joins them to B's
    // decoded batches by source slot, using R10 Lights → Pads semantics.
    if (k) lights.copyWithin(k*40, (k-1)*40, k*40)
    const drySource = a.taps[2*4+3] - 1
    if (drySource >= 0) receipts[0][drySource] = k
    const source = a.taps[3*4+3] - 1
    if (source >= 0) {
      receipts[1][source] = k
      for (const msg of bySlot.get(source)) {
        const pad = tabs ? pitches.indexOf(msg[1]) : msg[1] - 48
        const led = [0x96, pad, attack(msg) ? 21 : 0]
        if (!valid('lights', led)) throw Error('Invalid LED')
        feedback.push([source,k,led])
        lights[k*40+pad] = led[2]
      }
    }
  }
  return {lead, fault, queue, block, tabs, pcm, mix, boards, played, direct, epoch, events, feedback, lights, receipts,
          hop, restart, cut, grant, back, wet, stateBytes:a.api.stateBytes(), captureBytes:a.api.captureBytes()}
}

export function compare(run, baseline) {
  const {pcm, mix} = run
  const onset = [-1,-1,-1,-1], differences = [0,0,0,0,0], first = [-1,-1,-1,-1,-1]
  let changed = 0, zeros = 0, fresh = -1, longest = 0, silence = 0, start = -1
  const touched = new Uint8Array(slots)
  const peaks = Array.from({length:4},()=>new Uint16Array(slots))
  for (let i = 0; i < mix.length; i++) {
    const k = i >>> 5
    let dirty = false
    for (let ch = 0; ch < 4; ch++) {
      const n = i*4+ch
      if (ch < 3) {
        peaks[ch][k] = Math.max(peaks[ch][k],Math.abs(pcm[n]))
        if (onset[ch] < 0 && pcm[n]) onset[ch] = i
      }
      if (pcm[n] !== baseline.pcm[n]) {
        differences[ch]++
        if (first[ch] < 0) first[ch] = i
        dirty = true
      }
    }
    if (dirty) changed++
    if (pcm[i*4+2] !== pcm[i*4+1] && onset[3] < 0) onset[3] = i
    if (run.restart === 2 && !run.direct[k] && k >= run.back && fresh < 0 && mix[i] !== pcm[i*4+1]) fresh = i
    peaks[3][k] = Math.max(peaks[3][k], Math.abs(mix[i]))
    if (mix[i] !== baseline.mix[i]) {
      differences[4]++
      if (first[4] < 0) first[4] = i
      if (!mix[i]) zeros++
      dirty = true
    }
    if (dirty) touched[k] = 1
    if (k >= run.cut && k < 2100) {
      silence = mix[i] ? 0 : silence+1
      if (silence > longest) { longest = silence; start = i+1-longest }
    }
  }
  const attacks = run.played.filter(row=>row[3] === 0x90).length
  const releases = run.played.length - attacks
  const missing = [0,0]
  for (let k = 0; k < slots; k++) {
    for (let link = 0; link < 2; link++) {
      const count = pcm[(k*frames+4+link)*4+3]
      missing[link] += count & 15
    }
  }
  return {onset, differences, first, changed, zeros, fresh, longest, start, touched, peaks,
          attacks, releases, missing:missing.map(n=>releases-n)}
}

export const profiles = [
  {name:'YD · RP2040', sram:264, psram:0, clock:120, isa:'M0+'},
  {name:'RP2350', sram:520, psram:0, clock:150, isa:'M33'},
  {name:'RP2350 + PSRAM', sram:520, psram:8192, clock:150, isa:'M33'}
]

// Capacity experiment on A. The independent analysis trace above is always
// available to the host. Simulated capture storage is bounded and wraps.
export function storeTrace(run, profile, fitted = true) {
  const ram = profile.sram*1024, bank = fitted ? profile.psram*1024 : 0
  const common = run.stateBytes + depth*3*bytes + 8192 + 65536
  const hot = common + run.captureBytes
  const chunk = frames*8
  const capacity = Math.min(slots, Math.floor(((bank || ram) - (bank ? 0 : hot))/chunk))
  if (capacity <= 0 || hot > ram) throw RangeError('No internal room for A')
  const ring = new Int16Array(capacity * frames * 4)
  for (let k = 0; k < slots; k++) {
    const pos = k * frames * 4
    ring.set(run.pcm.subarray(pos, pos + frames*4), (k % capacity) * frames*4)
  }
  return {common, hot, capacity, ring, ram, bank, first:slots-capacity,
          internal:hot + (bank ? 0 : ring.byteLength), external:bank ? ring.byteLength : 0}
}

export async function fingerprint(samples) {
  const digest = await crypto.subtle.digest('SHA-256', samples)
  return Array.from(new Uint8Array(digest), b=>b.toString(16).padStart(2,'0')).join('')
}

// The R23 digest covers one selected mono window. R02 covers all four
// channels, including the marker. Never compare one with the other.
export async function evidence(run, inputs) {
  const fault = run.fault
  if (run.tabs || run.block || run.queue.some(Boolean)) return null
  if (fault === 'restartC' && run.lead === 2) {
    const hash = await fingerprint(run.mix.subarray(600*frames,2700*frames))
    return {match:hash === inputs.loss.hash, hash, name:'R23 · 67,200 mono frames'}
  }
  if (fault !== 'clean' && fault !== 'slow') return null
  const hash = await fingerprint(run.pcm)
  const takes = inputs.takes.filter(t=>t.lead === run.lead && t.slow === (fault === 'slow'))
  return {match:takes.length > 0 && takes.every(t=>t.hash === hash), hash,
          name:'R02 · ' + takes.length + ' takes × 4 channels'}
}
