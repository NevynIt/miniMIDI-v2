// Port and report layout are shared with the one C++ block owner (rig.hpp).
export const JOIN = 1, CONNECT = 2, CUT = 3, FILL = 4, CLEAR = 5
export const online = (s, id) => Boolean(s.connected & (1 << id))
export const wired = (s, from, to) => Boolean(s.routes[from] & (1 << to))

export async function openPatch(bytes) {
  const { instance } = await WebAssembly.instantiate(bytes)
  const x = instance.exports
  x._initialize()
  if (x.boot()) throw new Error('Failed to start Patchbay')
  const mem = x.memory.buffer, data = new Uint8Array(mem)
  const decoder = new TextDecoder()
  const ports = Array.from({length: 26}, (_, id) => {
    const ptr = x.label(id), at = x.jacks() + 4 * id
    const name = decoder.decode(data.subarray(ptr, data.indexOf(0, ptr)))
    const [role, slot, bank, pair] = data.subarray(at, at + 4)
    const label = role === 2 ? name + (pair > id ? ' L' : ' R') : name
    return Object.freeze({id, name, label, role, slot, bank, pair})
  })
  function read() {
    // Capture the active wiring, receipts count and held voices together.
    const raw = new Uint32Array(mem, x.snapshot(), 98).slice()
    const [lo, hi, revision, connected, cables, attacks, releases, drops, delivered,
      muted, down, clips, receipts, skips, highWater, running] = raw
    return {raw, frame: hi * 4294967296 + lo, revision, connected, cables, attacks,
      releases, drops, delivered, muted, down, clips, receipts, skips, highWater, running,
      routes: raw.subarray(16, 42), generation: raw.subarray(42, 68),
      held: raw.subarray(68, 92), last: raw.subarray(92)}
  }
  return {x, ports: Object.freeze(ports), read}
}

// Selectors have no reference to a writable engine. Keep the absent slot in
// every layout. In a stereo pair the first destination selects L→L or L→R.
export function project(ports, s, audio, view, left = 0, right = 0) {
  const group = view === 'bundles', banks = view === 'banks'
  const sources = ports.filter(p => p.role === (audio ? 2 : 0) &&
    (!banks || p.bank === left) && (!group || p.id < p.pair))
  const sinks = ports.filter(p => p.role === (audio ? 3 : 1) && (!banks || p.bank === right))
  const cells = sources.flatMap(({id: a, pair}) => sinks.map(({id: b, pair: target}) => {
    const enabled = online(s, a) && online(s, b)
    const links = [[a, b]]
    if (group) links.push([pair, audio ? target : b])
    const mask = links.reduce((m, [f, t], bit) => m | (Number(wired(s, f, t)) << bit), 0)
    const op = group ? (mask === 3 ? CLEAR : FILL) : (mask ? CUT : CONNECT)
    return {a, b, links, mask, enabled, op}
  }))
  return {sources, sinks, cells}
}
