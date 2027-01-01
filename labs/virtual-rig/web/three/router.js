// One in-memory patch per origin, worker URL and name. No audio leaves a page.
import { appendTrace, clock, compatible, devices, inputs, ports, starter, valid } from './ports.js'

const peers = new Map()
// The wizard creates one direct duplex cable per controller instance.
// Unnamed sessions retain the original three-page patch and trace.
const direct = self.name?.startsWith('miniMIDI.virtual-rig.v1:')
const cables = new Set(direct ? ['keys>voices', 'lights>pads'] : starter)
function accepts(from, event) {
  if (!direct) return valid(from, event.bytes)
  const {bytes, cable = 0} = event
  return (cable === 0 || cable === 1) && Array.isArray(bytes) && bytes.length === 3 &&
    bytes.every(Number.isInteger) && [8, 9, 11].includes(bytes[0] >> 4) &&
    bytes[0] >= 128 && bytes[0] <= 191 && bytes.slice(1).every(n => n >= 0 && n < 128)
}
const trace = []
let generation = 0
let revision = 0
let epoch = 0
let paused = false
let sequence = 0
let row = 0
let lastStamp = 0
let ticket = 0
let pending = []
let timer

function broadcast(message) {
  for (const peer of peers.values()) peer.port.postMessage(message)
}

function log(fields) {
  if (direct) return
  const entry = { time: clock(), row: fields.row ?? ++row, ...fields }
  appendTrace(trace, entry)
  broadcast({ type: 'trace', entry })
}

function snapshot() {
  const online = {}
  for (const [role, { gen, hidden }] of peers) online[role] = { gen, hidden }
  broadcast({ type: 'state', online, cables: [...cables], revision, paused, epoch })
}

function retire(peer, reason) {
  if (peers.get(peer.role) !== peer) return
  peers.delete(peer.role)
  // Remove work owned by this binding, including downstream echoes in transit.
  pending = pending.filter(event => !event.via.includes(peer.gen))
  for (const delivery of peer.inflight.values()) log({ kind: 'no ack', ...delivery })
  for (const dest of peers.values()) {
    for (const [seq, event] of dest.inflight) {
      if (event.via.includes(peer.gen)) {
        dest.inflight.delete(seq)
        log({ kind: 'no ack', ...event })
      }
    }
  }
  peer.port.postMessage({ type: 'offline', reason })
  peer.port.close()
  snapshot()
  log({ kind: reason, role: peer.role, gen: peer.gen })
  schedule()
}

function edit(peer, msg) {
  const { from, to, enabled } = msg
  if (!compatible(from, to) || typeof enabled !== 'boolean') return reject(peer, 'Invalid cable')
  if (msg.revision !== revision) return reject(peer, 'Wiring changed. Try again.')
  const id = from + '>' + to
  if (cables.has(id) === enabled) return
  if (enabled) cables.add(id)
  else cables.delete(id)
  revision++
  snapshot()
  log({ kind: enabled ? 'patch' : 'cut', from, to, revision })
}

function reject(peer, reason) {
  peer.port.postMessage({ type: 'error', reason })
}

// Future batches share one bounded, ordered queue. No page timer drives the notes.
function enqueue(peer, events, parent) {
  const from = devices[peer.role].send
  const now = clock()
  if (!Array.isArray(events) || !events.length || events.length > 256 ||
      events.some(e => !e || !accepts(from, e) || !Number.isFinite(e.due) ||
        e.due < now - 30000 || e.due > now + 30000)) return reject(peer, 'Invalid MIDI or time')
  if (pending.filter(e => e.from === from).length + events.length > 512) {
    log({ kind: 'queue full', from })
    return reject(peer, 'MIDI queue full')
  }
  const via = [...new Set([...(parent?.via || []), peer.gen])]
  for (const { bytes, due, cable = 0 } of events) {
    pending.push({ cable, from, bytes, due, order: ++ticket, via, born: parent?.born ?? generation })
  }
  pending.sort((a, b) => a.due - b.due || a.order - b.order)
  schedule()
}

function schedule() {
  clearTimeout(timer)
  while (pending.length && pending[0].due <= clock()) route(pending.shift())
  // Avoid a fractional timeout rounding down and needing a second, clamped wake.
  if (pending.length) timer = setTimeout(schedule, Math.ceil(pending[0].due - clock()))
}

function route(event) {
  const { from, due, bytes, via, born } = event
  // A late sender cannot rewind the dispatched stream. Keep its original target.
  lastStamp = Math.max(lastStamp, due)
  const frame = { cable: event.cable, seq: ++sequence, stamp: lastStamp, due, sent: clock(), from, bytes, via, born }
  let patched = false
  for (const to of inputs) {
    if (!cables.has(from + '>' + to)) continue
    patched = true
    const dest = peers.get(ports[to].role)
    // A replacement may not inherit traffic prepared for a previous binding.
    if (!dest || dest.gen > born) {
      log({ kind: 'pending', ...frame, to })
    } else if (dest.inflight.size >= 128) {
      log({ kind: 'sink full', ...frame, to })
    } else {
      const delivery = { ...frame, to, gen: dest.gen, row: ++row }
      dest.inflight.set(frame.seq, delivery)
      dest.port.postMessage({ type: 'midi', ...delivery })
    }
  }
  if (!patched) log({ kind: 'unpatched', ...frame })
}

function received(peer, msg) {
  const frame = peer.inflight.get(msg.seq)
  if (!frame || !Number.isFinite(msg.received)) return
  peer.inflight.delete(msg.seq)
  log({ kind: 'received', ...frame, received: msg.received, hidden: msg.hidden })
  // Only an acknowledged delivery can produce a through note or LED reply.
  if (msg.reply) enqueue(peer, [msg.reply], frame)
}

function handle(peer, msg) {
  if (peers.get(peer.role) !== peer || !msg) return
  switch (msg.type) {
    case 'bye': return retire(peer, 'detached')
    case 'alive':
      peer.seen = clock()
      if (peer.hidden !== msg.hidden) {
        peer.hidden = msg.hidden
        snapshot()
      }
      break
    case 'edit': return direct ? undefined : edit(peer, msg)
    case 'panic':
      if (paused === msg.paused || typeof msg.paused !== 'boolean') return
      paused = msg.paused
      epoch++
      pending = []
      clearTimeout(timer)
      for (const dest of peers.values()) dest.inflight.clear()
      snapshot()
      log({ kind: paused ? 'panic' : 'resume', role: peer.role })
      break
    case 'send':
      if (!paused && msg.epoch === epoch) enqueue(peer, msg.events)
      break
    case 'ack':
      if (!paused && msg.epoch === epoch) received(peer, msg)
      break
  }
}

self.onconnect = ({ ports: [port] }) => {
  port.onmessage = ({ data }) => {
    const role = data?.role
    if (data?.type !== 'join' || (direct && role === 'sequencer') || !Object.hasOwn(devices, role) || peers.has(role)) {
      port.postMessage({ type: 'offline', reason: peers.has(role) ? 'Already open in another tab' : 'Unknown device' })
      port.close()
      return
    }
    const peer = { port, role, gen: ++generation, hidden: data.hidden, seen: clock(), inflight: new Map() }
    peers.set(role, peer)
    port.onmessage = e => handle(peer, e.data)
    port.addEventListener('close', () => retire(peer, 'closed'))
    port.onmessageerror = () => retire(peer, 'fault')
    port.postMessage({ type: 'joined', gen: peer.gen, trace })
    snapshot()
    log({ kind: 'joined', role, gen: peer.gen })
  }
}

// pagehide is the fast path. Worker pings also cover a lost renderer or frozen tab.
setInterval(() => {
  for (const peer of peers.values()) {
    if (clock() - peer.seen > 8000) retire(peer, 'expired')
    else peer.port.postMessage({ type: 'ping' })
  }
}, 2000)

// Dedicated worker fallback for a direct pair. Only the transport changes.
// The same queue, epoch checks, port validation and liveness rules apply.
if (direct && typeof SharedWorkerGlobalScope === 'undefined') {
  self.onmessage = event => {
    self.onconnect(event)
    const channel = new BroadcastChannel(self.name)
    const port = {
      postMessage: message => channel.postMessage(message),
      addEventListener() {},
      close() { self.onconnect({ports:[port]}) },
    }
    self.onconnect({ports:[port]})
    channel.onmessage = event => {
      if(event.data?.type==='join' && peers.has('controller')) return
      port.onmessage(event)
    }
    channel.onmessageerror = () => port.onmessageerror?.()
  }
}
