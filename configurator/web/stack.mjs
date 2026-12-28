// Fixed backplane wiring from hardware/*/interface and docs/product-guide/miniMIDI-v2.md.
// The stack records the recipe. The normal design graph remains editable after creation.
export const expansionNames = Object.freeze({
  audio: 'Audio',
  ui: 'UI',
  processing: 'Processing',
  wireless: 'Wireless Processing',
  compute: 'Compute',
  led: 'LED',
  trs: 'TRS MIDI',
  cv: 'Eurorack CV and gate',
  spacer: 'Spacer',
})

const capacities = {base: 4, baseTwo: 4, compact: 2}
const addresses = [0x70, 0x71, 0x73, 0x77]
const terminal = new Set(['ui', 'led'])
const clocks = {bclk: 'GP20', fs: 'GP21'}

export function buildStack({base, bays, sd = true}, profiles) {
  if (!Object.hasOwn(capacities, base)) throw Error('Choose a miniMIDI Base.')
  const compact = base === 'compact'
  if (!Array.isArray(bays) || bays.length > capacities[base] || typeof sd !== 'boolean')
    throw Error('Check the number of bays and the card selection.')
  const stacks = Array.from({length: capacities[base]}, (_, i) => {
    const row = i < bays.length ? bays[i] : []
    if (!Array.isArray(row) || row.length > 4)
      throw Error('Each bay supports at most four positions.')
    for (const [h, part] of row.entries()) {
      if (!Object.hasOwn(expansionNames, part)) throw Error('Choose an expansion or a Spacer.')
      if (terminal.has(part) && h !== row.length - 1)
        throw Error(expansionNames[part] + ' must be the outermost board in bay ' + (i + 1) + '.')
    }
    return [...row]
  })
  const stack = {base, bays: stacks, sd}
  const design = {
    kind: 'hardware-design', version: 1, name: '', primary: 'main', stack,
    components: [], buses: [], connections: [], locks: [], groups: [], assembly: [],
  }
  const notes = []
  const latest = new Map()
  for (const p of profiles) {
    if ((latest.get(p.id)?.revision ?? 0) < p.revision) latest.set(p.id, p)
  }
  function part(id, profile) {
    const p = latest.get(profile)
    if (!p) throw Error('Restore the ' + profile + ' profile to build this stack.')
    design.components.push({id, profile, revision: p.revision,
      ...(p.usb?.selector && {usbMode: 'detect'})})
    return id
  }
  function bus(id, type, via, controller = 'main') {
    if (!design.buses.some(b => b.id === id)) {
      const entry = {id, type, controller}
      if (via) entry.via = via
      design.buses.push(entry)
    }
    return id
  }
  function link(bus, component, port, pins, options = {}) {
    const id = component + '-' + port
    design.connections.push({id, bus, component, port, pins: {...pins}, ...options})
    for (const signal of Object.keys(pins)) design.locks.push({connection: id, signal})
    return id
  }
  part('main', base)
  design.name = latest.get(base).name + ' • Stack'
  if (sd) {
    link(bus('cards', 'spi'), part('storage', 'sd'), 'card',
      {sck: 'GP18', mosi: 'GP19', miso: 'GP16', cs: 'GP17'})
  }
  const rootPins = {sda: 'GP28', scl: 'GP29'}
  const select = compact ? null :
    link(bus('root', 'i2c'), part('bays', 'rootMux'), 'switch', rootPins)
  for (const [bay, row] of stacks.entries()) {
    const slot = 'bay' + (bay + 1)
    const face = compact ? (bay ? 'Bottom' : 'Top') : 'Bay ' + (bay + 1)
    const pins = compact
      ? (bay ? {sda: 'GP10', scl: 'GP11'} : {sda: 'GP4', scl: 'GP5'})
      : rootPins
    for (const [height, type] of row.entries()) {
      const prefix = slot + 'h' + (height + 1)
      const title = face + ' · ' + (height + 1) + ' · ' + expansionNames[type]
      if (type === 'spacer') {
        notes.push(title + ' advances the height straps without an I²C endpoint.')
        continue
      }
      const start = design.components.length
      const branch = bus(slot, 'i2c', compact ? null : {connection: select, channel: bay})
      const split = type === 'audio' || type === 'ui'
      const module = part(prefix + '-' + (split ? 'mux' : type), split ? 'mux' : type)
      const connection = link(branch, module, 'switch', pins, {address: addresses[height]})
      const local = bus(prefix + 'Local', 'i2c', {connection, channel: 0})
      link(local, split ? part(prefix + '-id', 'eeprom') : module, 'descriptor', pins)
      if (type === 'audio') {
        const codec = part(prefix + '-codec', 'codec')
        link(local, codec, 'control', pins)
        link(bus('stream', 'tdm'), codec, 'audio', {...clocks, din: 'GP22', dout: 'GP23'})
      } else if (type === 'ui') {
        link(local, part(prefix + '-keys', 'ui'), 'buttons', pins)
        link(local, part(prefix + '-screen', 'oled'), 'display', pins)
      } else if (type === 'led') {
        link(bus(slot + 'Term0', 'gpio'), part(prefix + '-pixels', 'pixel'), 'input',
          {data: 'GP' + (2 + 4 * bay)})
      } else {
        const profile = latest.get(type)
        const peer = profile.extensions?.backplane
        for (let lane = 0; lane < 4; lane++) {
          const endpoint = peer ? module : part(prefix + '-D' + lane, 'lane')
          const options = {clock: 'follower'}
          if (peer) options.peerPins = {bclk: peer.clock[0], fs: peer.clock[1], data: peer.receive[lane]}
          link(bus(peer ? 'sharedData' : 'MCU_D' + lane, 'tdm'), endpoint, peer ? 'lane' + lane : 'audio',
            {...clocks, data:'GP' + (24 + lane)}, options)
        }
        const socket = profile.wiring?.routes.find(route => route.id === 'localCard')
        if (socket) {
          link(bus(prefix + 'Card', 'spi', null, module), part(prefix + '-J6','sd'), 'card', socket.pins)
          notes.push(title + ' has its own SPI reader. Confirm J6 is fitted and media is present.')
        }
      }
      design.groups.push({id: prefix, name: title, groups: [], ports: [],
        components: design.components.slice(start).map(c => c.id)})
    }
  }
  const types = new Set(stacks.flat())
  if (types.has('wireless')) notes.push('Wireless Processing receives D0–D3. Only D0 can drive the MCU bus.')
  if (types.has('compute')) notes.push('The Base discovers each Compute board at one address. U1 starts U2, U3 and U4 over SWD.')
  if (types.has('led')) notes.push('LED uses the default TERM0 data selector. Check its power selector separately.')
  if (types.has('ui')) notes.push('UI assumes a display fitted at 0x3C.')
  if (design.buses.some(b => b.type === 'tdm'))
    notes.push('The Base supplies BCLK and FS. Assign TDM time slots and output enables in firmware before use.')
  notes.push('Open one module switch channel at a time for discovery. Check mechanical fit and power separately.')
  return {design, notes}
}
