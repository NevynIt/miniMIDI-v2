import assert from 'node:assert/strict'
import {readFileSync, writeFileSync} from 'node:fs'
import {execFileSync} from 'node:child_process'
import {createHash} from 'node:crypto'
import {openPatch, project, JOIN, CONNECT, CUT, FILL} from './host.mjs'

const dir = '../build/r89/', native = dir + 'native'
const bytes = readFileSync(dir + 'rig.wasm')
const modes = ['five', 'join', 'cutRight', 'patchNova']
const frames = 192000, join = 69632, gateOff = 182400
const lanes = [5,6,8,9,11,12,14,15,17,18,20,21,22,23,24,25]
const digest = data => createHash('sha256').update(data).digest('hex')
const report = {rate: 48000, frames, join, gateOff, lanes, cases: []}
const sequence = readFileSync(dir + 'score.inc','utf8').trim().split('\n')
  .map(line => line.match(/\d+/g).map(Number))
const csv = ['case,framesPerBlock,frame,source,destination,cable,status,key,velocity,result']
const save = (path, text) => {
  if (process.argv[2] === 'record') writeFileSync(path, text)
  else assert.equal(readFileSync(path, 'utf8'), text, path)
}
execFileSync(native, [], {stdio:'inherit'})

// Independent expected graph. Compare all bits including currently hidden banks.
function routes(joined, cut, patched) {
  const edges = [[0,4],[1,4],[2,7],[2,13],[3,10],[3,16],[8,24]]
  for (let id = 5; id <= 17; id += 3) {
    edges.push([id,22])
    if (id !== 5 || !cut) edges.push([id+1,23])
  }
  if (patched >= 1) edges.push([3,19])
  if (patched === 2) edges.push([20,22],[21,23])
  const bits = new Uint32Array(26), gen = new Uint32Array(26)
  for (const [a,b] of edges) bits[a] |= 1 << b
  gen.fill(joined ? 2 : 1, 19, 22)
  return {bits, gen, cables: edges.length, running: joined ? 6 : 5,
    revision: 1 + Number(joined) + Number(cut) + patched,
    connected: (1 << 26) - 1 - (joined ? 0 : 7 << 19)}
}

// Fixture score → per-destination ordered receipts, independent of the renderer.
// The C++ callback drains each receiver before running the next one.
function deliveries(play) {
  const events = [[0,0,144,48,96],[gateOff,0,128,48,0]]
  for (const cycle of [0,96000])
    for (const [frame,...data] of sequence) events.push([frame+cycle,...data])
  const dests = [[4],[4],[7,13],[10,16]]
  return events.flatMap(([frame,src,status,key,value]) => {
    const targets = [...dests[src]]
    if (play && src === 3 && frame >= 76800) targets.push(19)
    return targets.map(dest => [frame,src,dest,src,status,key,value,status === 144 && value ? 1 : 2])
  }).sort((a,b) => a[0]-b[0] || a[2]-b[2])
}

const nav = [false,true].flatMap(audio =>
  [['banks',0,0],['banks',1,0],['banks',1,1],['banks',0,1],['matrix'],['bundles']]
    .map(args => [audio,...args]))

function verifyView(ports, s, x, args) {
  const [audio, view] = args
  const p = project(ports, s, ...args)
  assert.equal(p.cells.length, (audio ? 48 : 24) / ({matrix:1, banks:4, bundles:2}[view]))
  for (const cell of p.cells) {
    const {a,b,enabled,mask} = cell
    assert.equal(enabled, ![19,20,21].includes(audio ? a : b) || s.running === 6)
    if (view === 'bundles') assert.equal(enabled ? mask : 4, x.mask(a,b))
    else assert.equal(mask, (s.routes[a] >>> b) & 1)
  }
  return p.cells.flatMap(c => c.links).map(([a,b]) => a+'-'+b)
}

async function run(width, variant, reference) {
  const mode = modes[variant], cutAt = Math.ceil(70304 / width) * width
  const {x,ports,read} = await openPatch(bytes)
  report.rackBytes = x.footprint()
  const raw = execFileSync(native,[width,variant].map(String), {maxBuffer:24*1024*1024})
  let cursor = 0
  function match(ptr, length) {
    assert.ok(raw.subarray(cursor,cursor+length).equals(Buffer.from(x.memory.buffer,ptr,length)),
      'Native vs WASM divergence at stream byte '+cursor)
    cursor += length
  }
  const jacks = Buffer.from(x.memory.buffer, x.jacks(), 104)
  const original = Buffer.from(jacks)
  match(x.jacks(), 104)
  const sounds = Object.fromEntries(lanes.map(id => [id, new Int16Array(frames)]))
  const events = [], expected = deliveries(variant === 3)
  const held = new Uint32Array(24), last = new Uint32Array(6)
  let s, layoutChecks = 0, checksWithC3 = 0, attacks = 0, graph, revisions = 0
  const changes = []
  for (let f = 0; f < frames; f += width) {
    const edit = (action, from = 0, to = 0) => {
      assert.equal(x.edit(action,from,to,s.revision), 0)
      assert.deepEqual(read().raw, s.raw)
      changes.push([f,action,from,to])
    }
    if (variant && f === join) edit(JOIN)
    if (variant === 2 && f === cutAt) edit(CUT,6,23)
    if (variant === 3 && f === 76800) edit(CONNECT,3,19)
    if (variant === 3 && f === 80000) edit(FILL,20,22)
    if (f === gateOff) x.gate(0)
    assert.equal(x.advance(width),0)
    s = read()
    assert.equal(s.frame, f + width)
    if (s.revision !== revisions) {
      graph = routes(Boolean(variant && f >= join), variant === 2 && f >= cutAt,
        variant === 3 ? Number(f >= 76800)+Number(f >= 80000) : 0)
      revisions = s.revision
      if (variant) for (const audio of [false,true]) {
        const sets = nav.filter(row => row[0] === audio).map(args => verifyView(ports,s,x,args))
        assert.deepEqual(sets.slice(0,4).flat().sort(), sets[4].sort())
        assert.deepEqual(sets[5].sort(), sets[4])
      }
    }
    assert.equal(s.revision, changes.length + 1)
    for (const field of ['running','revision','connected','cables']) assert.equal(s[field],graph[field])
    assert.deepEqual(s.routes,graph.bits)
    assert.deepEqual(s.generation,graph.gen)
    assert.equal(s.drops + s.clips + s.skips + s.muted, 0)
    assert.equal(x.mask(5,22), variant === 2 && f >= cutAt ? 1 : 3)
    assert.equal(x.mask(8,24),1)
    if (variant) {
      verifyView(ports,s,x,nav[layoutChecks++ % nav.length])
      if (s.held[0] & 1) ++checksWithC3
      assert.deepEqual(read().raw,s.raw)
    }
    assert.ok(jacks.equals(original))
    match(x.snapshot(),392)
    match(x.receipts(),32*s.receipts)
    for (let n = 0; n < s.receipts; ++n) {
      const row = [...new Uint32Array(x.memory.buffer,x.receipts()+32*n,8)]
      assert.ok(row[0] < width)
      row[0] += f
      assert.deepEqual(row,expected[events.length])
      events.push(row)
      csv.push([mode,width,...row].join(','))
      const [frame,src,dest,,,key,,result] = row
      const slot = (dest-4)/3, voice = 4*slot+src
      if (result === 1) { held[voice] |= 1 << (key-48); ++attacks }
      else held[voice] &= ~(1 << (key-48))
      last[slot] = frame
    }
    assert.equal(s.delivered,events.length)
    assert.equal(s.attacks,attacks)
    assert.equal(s.releases,events.length-attacks)
    assert.deepEqual(s.held,held)
    assert.deepEqual(s.last,last)
    if (f === join || f === 70720 || f === 71680) {
      assert.equal(held[0], f === join ? 4097 : 1)
      assert.equal(held[1], f === 71680 ? 0 : 4096)
    }
    for (const id of lanes) {
      const at = x.pcm(id)
      match(at,4*width)
      sounds[id].set(new Int32Array(x.memory.buffer,at,width),f)
    }
  }
  assert.equal(cursor,raw.length)
  assert.deepEqual(events,expected)
  assert.ok(!held.some(Boolean))
  assert.equal(s.attacks,s.releases)
  // Reconstruct both output buses from source jacks, then independently
  // account for every changed sample against the stationary five-synth take.
  const changed = {}, first = {}
  for (let i = 0; i < frames; ++i) {
    for (let side = 0; side < 2; ++side) {
      let mix = 0
      for (let id = 5+side; id <= 21; id += 3) {
        if (id === 6 && variant === 2 && i >= cutAt) continue
        if (id >= 20 && !(variant === 3 && i >= 80000)) continue
        mix += sounds[id][i]
      }
      assert.equal(sounds[22+side][i],mix)
    }
    assert.equal(sounds[24][i],sounds[8][i])
    assert.equal(sounds[25][i],0)
  }
  for (const id of lanes) {
    const active = id !== 25 && (variant === 3 || ![20,21].includes(id))
    assert.equal(sounds[id].some(Boolean),active)
    if (!reference) continue
    for (let i = 0; i < frames; ++i) {
      const diff = sounds[id][i] - reference.sounds[id][i]
      if (!diff) continue
      changed[id] = (changed[id] || 0) + 1
      first[id] ??= i
      if (variant === 2 && id === 23 && i >= cutAt) assert.equal(diff,-sounds[6][i])
      else if (variant === 3 && [20,21,22,23].includes(id) && i >= 99072)
        assert.equal(diff,sounds[id >= 22 ? id-2 : id][i])
      else assert.fail('Unexpected PCM difference on port '+id+' at '+i)
    }
  }
  assert.deepEqual(Object.keys(changed).map(Number),
    variant === 2 ? [23] : variant === 3 ? [20,21,22,23] : [])
  if (reference) assert.deepEqual(events.filter(e => e[2] !== 19),reference.events)
  const pcm = digest(Buffer.concat(lanes.map(id => Buffer.from(sounds[id].buffer))))
  const midi = digest(JSON.stringify(events))
  report.cases.push({mode,width,changes,layoutChecks,checksWithC3,revision:s.revision,cables:s.cables,
    attacks, releases:s.releases, deliveries:events.length, highWater:s.highWater,
    drops:s.drops, clips:s.clips, orphans:s.skips, remainingNotes:held.filter(Boolean).length,
    nativeStreamBytes:cursor, nativeWasmDifferences:0, unintendedGraphChanges:0,
    unexpectedPcmSamples:0, unexpectedDeliveries:0, changed, first, pcm, midi})
  console.log(mode, width, layoutChecks, 'view reads,',events.length,'deliveries, changed PCM by jack',changed)
  return {sounds,events}
}
for (const width of [32,64]) {
  const ref = await run(width,0)
  for (const variant of [1,2,3]) await run(width,variant,ref)
}
for (let i=0; i<4; ++i) {
  assert.equal(report.cases[i].midi, report.cases[i+4].midi)
  if (i !== 2) assert.equal(report.cases[i].pcm, report.cases[i+4].pcm)
}
save('results/report.json', JSON.stringify(report,null,2)+'\n')
save('results/events.csv', csv.join('\n')+'\n')
