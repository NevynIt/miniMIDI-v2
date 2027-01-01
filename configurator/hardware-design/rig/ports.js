// Port directions are from the page's point of view. Names are for display only.
export const devices = {
  controller: { name: 'Controller', page: './', send: 'keys', receive: 'pads' },
  sequencer: { name: 'Sequencer', page: 'sequencer.html', send: 'play', receive: 'capture' },
  synth: { name: 'Synth', page: 'synth.html', send: 'lights', receive: 'voices' },
}

export const ports = {
  keys:    { role: 'controller', name: 'Keys', kind: 'note' },
  play:    { role: 'sequencer', name: 'Play', kind: 'note' },
  lights:  { role: 'synth', name: 'Lights', kind: 'led' },
  capture: { role: 'sequencer', name: 'Capture', kind: 'note' },
  voices:  { role: 'synth', name: 'Voices', kind: 'note' },
  pads:    { role: 'controller', name: 'Pads', kind: 'led' },
}

export const outputs = Object.values(devices).map(d => d.send)
export const inputs = ['capture', 'voices', 'pads']
export const starter = ['keys>capture', 'play>voices', 'lights>pads']
export const clock = () => performance.timeOrigin + performance.now()
export const attack = ([status, , velocity]) => (status >> 4) === 9 && velocity !== 0

// Different receivers can acknowledge in any order. Keep the worker's dispatch order.
export function appendTrace(entries, entry) {
  let at = entries.length
  while (at && entries[at - 1].row > entry.row) at--
  entries.splice(at, 0, entry)
  if (entries.length > 512) entries.shift()
}

export function compatible(from, to) {
  return outputs.includes(from) && inputs.includes(to) && ports[from].kind === ports[to].kind
}

export function valid(from, bytes) {
  if (!Array.isArray(bytes) || bytes.length !== 3 || !bytes.every(Number.isInteger)) return false
  const [status, a, b] = bytes
  if (a < 0 || a > 127 || b < 0 || b > 127) return false
  if (from === 'lights') return status === 0x96 && a < 40
  return outputs.includes(from) && status >= 0x80 && status <= 0x9f
}
