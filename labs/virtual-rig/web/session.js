// One session per origin and browser profile. SharedWorker owns the patch,
// never PCM. A single user-selected worklet renders all named audio sources.
import { bank } from './lib/bank.js'
import { channel, voice, inputs, available, clock } from './model.js'

const peers = new Map()
const rig = {
  players: Array(5).fill(null), strips: Array.from({length: 7}, channel), master: 74,
  capture: true, panic: false, playing: false, recording: false, owner: null, tabs: [], score: null
}
let next = 0, lastView = 0
const add = (kind, sources = ({kit:2, strum:7})[bank[kind].key] ?? 1) => {
  const i = rig.players.indexOf(null)
  if (i < 0) return null
  const id = Date.now().toString(36) + '-' + ++next
  rig.players[i] = { id, sources, ...voice(kind) }
  rig.strips[i] = channel()
  return id
}
add(0, 1 | (1 << 6) | (1 << 7))
add(1, (1 << 8) | (1 << 9))
add(bank.findIndex(p=>p.key==='kit'), 2 | 4 | 8 | 16 | 32)
rig.strips[1].routes |= 8
rig.strips[5] = { ...channel(), level: 32, fx: 1 }
rig.strips[6] = { ...channel(), level: 27, fx: 2 }

function send(id, data) { peers.get(id)?.port.postMessage(data) }
function broadcast(data, role) {
  for (const [id, peer] of peers) if (!role || role === peer.page) send(id, data)
}
function update() {
  rig.tabs = Array.from(peers.values(), ({id, page, player}) => ({id, page, player}))
  broadcast({type: 'state', rig})
}
const int = (v, max = 127) => Number.isInteger(v) && v >= 0 && v <= max
const bytesOK = b => Array.isArray(b) && b.length === 3 && int(b[0],191) &&
  [128,144,176].includes(b[0] & 240) && int(b[1]) && int(b[2])
const sourceId = (peer, input) => input >= 2 ? input - 1 : peer.id * 2 + 10 + input
const connected = (player, input) => player && (player.sources & (1 << input))

function route(peer, input, bytes, when, direct) {
  if (rig.panic) return
  const source = sourceId(peer, input)
  const time = clock()
  const due = Number.isFinite(when) ? Math.min(time + 500, Math.max(time, when)) : time
  const targets = []
  rig.players.forEach((player, index) => {
    if (direct ? player?.id === direct : connected(player, input)) {
      targets.push(index)
      // Strum has a separate trigger port. A preview strikes its own note.
      const strum = bank[player.kind].key === 'strum'
      const inlet = strum && input>0 && input<6 ? 2 : 1
      const event = {type:'midi', id:player.id, index, source, bytes, due, inlet}
      send(rig.owner, event)
      if (direct && strum) send(rig.owner,{...event,inlet:2})
    }
  })
  const msg = {type: 'trace', input, bytes, due, targets, direct}
  broadcast(msg, 'patchbay')
  broadcast(msg, 'apc')
  if (input === 0 && !direct && rig.capture) send(rig.score, {type: 'record', bytes, source})
}

function release(peer, input, index) {
  const source = sourceId(peer, input)
  send(rig.owner, {type: 'release', source, index})
  if (input === 0 && index === undefined) send(rig.score, {type: 'release', source})
}
function releaseScore(peer) {
  for (let i = 2; i < inputs.length; i++) release(peer, i)
}
function leave(peer) {
  if (!peers.delete(peer.id)) return
  if (peer.id === rig.owner) rig.owner = null
  if (peer.id === rig.score) {
    rig.score = null
    rig.playing = rig.recording = false
    releaseScore(peer)
  }
  if (peer.page === 'apc') {
    release(peer, 0)
    release(peer, 1)
  }
  if (peer.page === 'synth' || peer.page === 'home') release(peer, 0)
  peer.port.close()
  update()
}

function transport(peer, op) {
  if (rig.panic && op !== 'stop') return send(peer.id,{type:'notice',message:'Press Resume before playing.'})
  if (!rig.score) send(peer.id, {type: 'notice', message: 'Open the Sequencer to use transport.'})
  else send(rig.score, {type: 'transport', op})
}
function apc(peer, m) {
  if (peer.page !== 'apc' || !bytesOK(m.bytes)) return
  const [status, a, b] = m.bytes
  if (m.input === 0) return route(peer, 0, m.bytes, m.due)
  if (status === 176 && a >= 48 && a < 56) {
    const row = a - 48, delta = b < 64 ? b : b - 128
    const cap = n => Math.max(0, Math.min(127, n + delta))
    if (row === 7) rig.master = cap(rig.master)
    else rig.strips[row].level = cap(rig.strips[row].level)
    update()
  } else if (a < 40) {
    route(peer, 1, [status, [36,38,42,50][a % 4], b], m.due)
    broadcast({type: 'pad', note: a, on: status === 144 && b > 0}, 'apc')
  } else if (status === 144 && b) {
    if (a === 91 || a === 81 || a === 93) transport(peer, {91:'play',81:'stop',93:'dub'}[a])
    if (a >= 82 && a <= 86) {
      if (rig.score) send(rig.score,{type:'scene',scene:a-82})
      else send(peer.id,{type:'notice',message:'Open the Sequencer to launch scenes.'})
    }
    if (a >= 64 && a < 72) {
      const row = a - 64
      if (row === 7) send(peer.id, {type:'notice', message:'Use K8 to adjust the master.'})
      else {
        rig.strips[row].mute = !rig.strips[row].mute
        update()
      }
    }
  }
}

function handle(peer, m) {
  peer.last = clock()
  const {id, page} = peer
  const i = rig.players.findIndex(p => p && p.id === m.id)
  const player = rig.players[i]
  const row = player ? i : m.row
  const strip = rig.strips[row]
  switch (m.type) {
    case 'bye': return leave(peer)
    case 'audio': rig.owner = id; break
    case 'silent': if (id !== rig.owner) return; rig.owner = null; break
    case 'levels': if (id === rig.owner) broadcast(m); return
    case 'resume': rig.panic = false; break
    case 'panic':
      rig.panic = true
      rig.playing = rig.recording = false
      broadcast({type:'panic'})
      break
    case 'add': {
      if (!int(m.kind, bank.length-1)) return
      const newId = add(m.kind)
      if (page === 'synth') peer.player = newId
      send(id,{type:'created', id:newId})
      break
    }
    case 'remove':
      if (!player) return
      rig.players[i] = null
      rig.strips[i] = channel()
      break
    case 'program':
      if (!player || !int(m.kind, bank.length-1)) return
      Object.assign(player, voice(m.kind))
      break
    case 'knob':
      if (!player || !int(m.cc) || !int(m.value) || !(m.cc in player.cc)) return
      player.cc[m.cc] = m.value
      break
    case 'input':
      if (!player || !int(m.input, inputs.length - 1)) return
      if (m.on === !!connected(player,m.input)) return
      player.sources ^= 1 << m.input
      if (!connected(player, m.input)) {
        if (m.input >= 2) release(peer, m.input, i)
        else for (const p of peers.values()) if (p.page === 'apc') release(p, m.input, i)
      }
      break
    case 'capture':
      rig.capture = !rig.capture
      if (!rig.capture) for (const p of peers.values()) if (p.page === 'apc')
        send(rig.score,{type:'release', source:sourceId(p,0)})
      break
    case 'master': if (!int(m.value)) return; rig.master = m.value; break
    case 'channel':
      if (!int(row,6) || (row < 5 && !player)) return
      if (['mute','solo'].includes(m.key)) strip[m.key] = !strip[m.key]
      else if (m.key === 'routes' && int(m.value,3) && (available(row) & (1 << m.value)))
        strip.routes ^= 1 << m.value
      else if (m.key === 'fx' && row >= 5 && int(m.value,3)) strip.fx = m.value
      else if (['level','pan'].includes(m.key) && int(m.value)) strip[m.key] = m.value
      else return
      break
    case 'preview':
      if (player && bytesOK(m.bytes)) route(peer, 0, m.bytes, m.due, m.id)
      return
    case 'apc': return apc(peer,m)
    case 'transport': return transport(peer,m.op)
    case 'subscribe':
      if (page==='apc') peer.surface = !!m.active
      return
    case 'scoreEdit':
      if (peer.surface && rig.score && m.action && m.score===rig.score)
        send(rig.score,{type:'scoreEdit',from:id,action:m.action})
      return
    case 'scoreView':
      if (id===rig.score) {
        for (const p of peers.values()) if (p.surface) send(p.id,{type:'scoreView',score:id,view:m.view})
        if (m.rejected) send(m.rejected,{type:'notice',message:'Edit unavailable. Check the current pattern and step.'})
      }
      return
    case 'ready':
      if (page !== 'sequencer' || rig.score) return
      rig.score = id
      break
    case 'track':
      if (id === rig.score && int(m.track,7) && bytesOK(m.bytes))
        route(peer, m.track+2, m.bytes, m.due)
      return
    case 'flush': if (id === rig.score) releaseScore(peer); return
    case 'running':
      if (id !== rig.score) return
      if (rig.panic && (m.playing || m.recording)) return send(id,{type:'panic'})
      rig.playing = !!m.playing
      rig.recording = !!m.recording
      break
    case 'pong': peer.waiting = false; return
    default: return
  }
  update()
}

self.onconnect = ({ports:[port]}) => {
  let peer
  port.onmessage = ({data:m}) => {
    if (!m || typeof m !== 'object') return
    if (peer) {
      if (peers.get(peer.id) === peer) handle(peer,m)
      return
    }
    if (m.type !== 'join' || !['home','apc','sequencer','patchbay','mixer','synth'].includes(m.page)) return
    let id = 1
    while (peers.has(id)) id++
    if (id > 120) return port.postMessage({type:'notice',message:'Too many tabs.'})
    peer = {port, id, page:m.page, player:m.player, last:clock()}
    peers.set(id, peer)
    send(id,{type:'welcome',id})
    update()
  }
  port.onmessageerror = () => { if (peer) leave(peer) }
}
// A bounded pulse keeps hidden score tabs independent of animation and page timers.
setInterval(() => {
  const peer = peers.get(rig.score)
  if (peer && !peer.waiting) {
    peer.waiting = true
    const snapshot = clock()-lastView >= 50 && Array.from(peers.values()).some(p=>p.surface)
    if (snapshot) lastView = clock()
    send(peer.id, {type:'tick',snapshot})
  }
}, 9)
setInterval(() => {
  for (const p of peers.values()) {
    if (clock() - p.last > 15000) leave(p)
    else send(p.id, {type:'ping'})
  }
}, 3000)
