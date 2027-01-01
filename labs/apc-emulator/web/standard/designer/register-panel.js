import { commands } from './registers.js'
import { address } from '../usb/labels.js'

// MM2 returns both the accepted program changes and the APC lamp bytes.
// Cache those replies until a gesture or page change, never poll in the DSP loop.
export function registerPanel(rack, layout) {
  if (!layout) return null
  const { count, sounds, inserts } = layout
  const programs = Array.from({ length: count }, (_, i) => i)
  const names = ['', ...sounds.map((key) => RackModel.types[key].name)]
  for (const [i, key] of inserts.entries()) names[65 + i] = RackModel.types[key].name
  Object.assign(names, { 81: 'Solo', 82: 'Layer', 83: 'Prev bank', 84: 'Next bank', 85: 'Chain' })
  programs.forEach((i) => {
    names[86 + i] = 'Layer ' + (i + 1)
  })
  let state, view, lamps, labels
  function read() {
    const flags = rack.command(commands.read + 16, 0)
    const active = programs.map((i) => rack.command(commands.read + i, 0))
    state = {
      active,
      focus: (flags >> 13) - 1,
      flags,
      fx: flags & 255,
      layer: !!(flags & 256),
      page: (flags >> 9) & 3,
      full: !!(flags & 2048),
      chain: !!(flags & 4096),
    }
    view = undefined
  }
  read()
  function reset() {
    rack.reset()
    state.active.forEach((v, i) => rack.command(commands.restore + i, v))
    rack.command(commands.restore + 16, state.fx & 127)
    rack.command(commands.restore + 19, state.fx >> 7)
    rack.command(commands.restore + 17, +state.layer)
    if (state.focus >= 0) rack.command(commands.focus, state.focus)
    rack.command(commands.restore + 18, state.page)
    rack.command(commands.chain, +state.chain)
    read()
  }
  function change(action, value) {
    rack.command(commands[action], value)
    read()
  }
  // Forward APC1's current page and raw MIDI address to the compiled rack.
  const context = (m) => (m[40] || m[55] ? -1 : (m[41] ? 16 : 0) | m[42])
  function handle(m, cable, [s, n, v]) {
    if (cable !== 1 || n >= 40 || ![128, 144].includes(s & 240)) return false
    const mode = context(m)
    if (mode < 0) return false
    const down = (s & 240) === 144 && v
    const handled = rack.command(commands.pad + (mode << 8) + n, down || 0)
    if (handled && down) read()
    return !!handled
  }
  function paint(m) {
    const mode = context(m)
    if (mode < 0) return m
    if (mode !== view) {
      view = mode
      lamps = new Map()
      labels = {}
      for (let i = 0; i < 40; i++) {
        const note = address(i)
        const reply = rack.command(commands.pad + (mode << 8) + note, 0)
        if (reply) {
          lamps.set(note, reply & 255)
          labels[i] = names[reply >> 8] ?? ''
        }
      }
    }
    const result = m.slice()
    for (const [n, colour] of lamps) result[n] = colour
    return result
  }
  function describe(model, m) {
    if (context(m) < 0 || !lamps?.size) return
    Object.assign(model.labels, labels)
    if (count) model.active = state.active.filter(Boolean).map((id) => names[id])
    model.hint = state.full
      ? 'All registers are in use. Turn one off or choose Solo.'
      : state.focus >= 0
        ? 'Choose a layer, then a sound. Solo mutes the other layers. Layer keeps them playing.'
        : (count ? 'Solo replaces the sound. Layer toggles up to ' + count + ' registers. ' : '') +
          (inserts.length
            ? inserts.length > 1
              ? 'Use Chain for multiple inserts. Tap a lit insert to bypass it.'
              : 'Tap an insert to switch it on or off.'
            : '')
  }
  return { layout, handle, change, reset, paint, describe, state: () => state }
}
