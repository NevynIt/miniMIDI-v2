import { cable } from './controllers/link.mjs'
import { lamps, lamp } from './stage-standard.mjs'
const $ = (id) => document.getElementById(id)

// Several cables may feed the same firmware port. Keep a note pressed until
// the last source releases it. Disconnecting a cable releases only its keys.
export function merge(send) {
  const held = new Map()
  function receive(owner, port, bytes) {
    const [s, n, v] = bytes
    const channel = s & 15
    const kind = s & 240
    if (kind !== 128 && kind !== 144) {
      if (kind === 176 && (n === 120 || n === 123)) release(owner, port, channel)
      else send(port, bytes)
      return
    }
    const key = port * 2048 + channel * 128 + n
    if (kind === 144 && v) {
      if (!held.has(key)) held.set(key, new Set())
      held.get(key).add(owner)
    } else {
      const group = held.get(key)
      if (!group?.delete(owner) || group.size) return
      held.delete(key)
    }
    send(port, bytes)
  }
  function release(owner, port, channel) {
    for (const [key, group] of held) {
      const p = key >> 11,
        ch = (key >> 7) & 15
      if (group.has(owner) && (port == null || p === port) && (channel == null || channel === ch))
        receive(owner, p, [128 + ch, key & 127, 0])
    }
  }
  return { receive, release, clear: () => held.clear() }
}

export function satellites(inputs, apc, output, wake, report, host) {
  const box = $('launchers'),
    list = $('connected')
  $('linkHint').textContent = output
    ? 'Open a controller, then tap inside the player to enable sound.' +
      (host ? ' Or choose a hardware output below.' : '')
    : 'Open one or more controllers. Each tab sends MIDI to this firmware.'
  const copies = new Map()
  box.replaceChildren()
  list.replaceChildren()
  const links = new Set()
  let leds
  function offer(name, model, input) {
    const b = document.createElement('button')
    b.dataset.model = model
    b.textContent = name + ' ↗'
    box.append(b)
    b.onclick = () => {
      if (!window.SharedWorker && !window.BroadcastChannel)
        return report('These tabs require SharedWorker or BroadcastChannel in the same browser.')
      const id = Array.from(crypto.getRandomValues(new Uint8Array(16)), (b) =>
        b.toString(16).padStart(2, '0'),
      ).join('')
      const dest = model === 'player'
      const url = new URL(
        dest
          ? 'webtracks/?player'
          : model === 'circuitTracks'
            ? 'webtracks/'
            : 'controllers/?model=' + model,
        location.href,
      )
      url.hash = 'room=' + id
      const index = 1 + (copies.get(model) || 0)
      copies.set(model, index)
      const title = name + ' #' + index
      const row = document.createElement('div'),
        label = document.createElement('span'),
        remove = document.createElement('button')
      remove.textContent = 'Disconnect'
      label.textContent = title + ' · Waiting for tab'
      row.append(label, remove)
      list.append(row)
      const item = { model }
      links.add(item)
      let closing = false
      function status(online, message) {
        if (closing) return
        label.textContent = title + ' · ' + message
        if (!online) input?.release(item)
        if (!item.online && online && model === 'apc' && leds)
          for (const n of lamps) item.link.send(lamp(n, leds[n]), 1)
        item.online = online
      }
      item.link = cable(id, true, (bytes, port) => input?.receive(item, port, bytes), status)
      remove.onclick = item.close = () => {
        closing = true
        links.delete(item)
        input?.release(item)
        item.link.close()
        row.remove()
      }
      wake()
      window.open(url, '_blank', 'noopener')
    }
  }
  if (apc) offer('APC Key 25', 'apc', apc)
  for (const [module, label] of [
    ['mpkMini3', 'MPK mini mk3'],
    ['circuitTracks', 'Circuit Tracks'],
  ]) {
    const input = inputs.get(module) ?? inputs.get('midiKeys') ?? inputs.get('midiIn')
    if (input) offer(label, module, input)
  }
  if (output) offer('Web Tracks player', 'player')
  $('satellites').hidden = !box.children.length
  const old = new Uint8Array(128)
  function outputMidi(bytes) {
    // Web Tracks implements the note and macro subset. Preserve other
    // bridge packets on the physical output without turning them into notes.
    if (![128, 144, 176].includes(bytes[0] & 240)) return
    for (const item of links) if (item.model === 'player') item.link.send(bytes)
  }
  return {
    active: () => [...links].some((item) => item.online || item.online === undefined),
    outputMidi,
    feedback(m, d, v) {
      for (const item of links)
        if (item.model === 'apc' && item.online)
          for (const n of lamps) if (leds?.[n] !== m[n]) item.link.send(lamp(n, m[n]), 1)
      if (apc) leds = m.slice()
      if (output) {
        for (let n = 0; n < 128; n++)
          if (old[n] !== d[n]) {
            for (let i = 0; i < 8; i++)
              if ((old[n] ^ d[n]) & (1 << i)) {
                const on = d[n] & (1 << i)
                outputMidi([(on ? 144 : 128) + i, n, on ? v[n] : 0])
              }
            old[n] = d[n]
          }
      }
    },
    dispose() {
      for (const item of links) item.close()
    },
  }
}
