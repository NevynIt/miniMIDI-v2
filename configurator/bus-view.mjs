// Follow connection IDs, even when two switches have the same address.
// Keep a broken draft editable and stop at the first missing or cyclic hop.
export function upstream(d, bus) {
  const steps = [],
    seen = new Set()
  while (bus?.via) {
    if (seen.has(bus.id)) return { steps, fault: 'Loop', cycleAt: bus.id }
    seen.add(bus.id)
    const { connection, channel } = bus.via
    const link = d.connections.find((c) => c.id === connection)
    steps.unshift({ link, connection, channel })
    bus = d.buses.find((b) => b.id === link?.bus)
  }
  return bus ? { steps, root: bus } : { steps, fault: 'Missing bus' }
}

// Preserve the portable v3 text used by the independent reader.
export function busPath(d, bus) {
  const { root, steps, fault, cycleAt } = upstream(d, bus)
  if (!steps.length) return ''
  return [
    fault === 'Loop' ? cycleAt + ' → Loop' : (root?.id ?? fault),
    ...steps.map(
      ({ link, connection, channel }) =>
        (link?.component ?? connection) + ' channel ' + channel,
    ),
  ].join(' → ')
}

export const position = (id) =>
  id
    .replace(
      /^bay(\d)h(\d)-?/,
      (_, b, h) => b + String.fromCharCode(64 + Number(h)) + ' ',
    )
    .trim()
export const hex = (v) => (v == null ? '' : '0x' + v.toString(16).toUpperCase())

const labels = {
  base: 'Base',
  baseTwo: 'Base',
  compact: 'Compact',
  rootMux: 'Base MUX',
  codec: 'Codec',
  oled: 'OLED',
  sd: 'microSD',
  sdio: 'microSD',
  pixel: 'Pixels',
  ui: 'Buttons',
  processing: 'Processing',
  wireless: 'Wireless',
  compute: 'Compute',
  trs: 'TRS',
  cv: 'CV',
  led: 'LED',
  pico: 'Pico',
  pico2: 'Pico 2',
}
export function partName(check, id, d) {
  const profile = check.resolved.get(id)?.id
  const site = d.stack && id.match(/^bay(\d)h(\d)-/)
  const location = site ? position(site[0]) + ' ' : ''
  if (site && profile === 'mux') {
    const kind = d.stack.bays[site[1] - 1]?.[site[2] - 1]
    return (
      location +
      (kind === 'audio' ? 'Audio ' : kind === 'ui' ? 'UI ' : '') +
      'MUX'
    )
  }
  if (id === 'storage' && d.stack) return 'Base microSD'
  if (site && profile === 'lane') return location + id.slice(site[0].length)
  const name = Object.hasOwn(labels, profile) ? labels[profile] : ''
  if (name && (site || ['main', 'bays'].includes(id))) return location + name
  return name && id.toLowerCase() !== name.toLowerCase()
    ? id + ' · ' + name
    : id
}
export function busTitle(d, bus) {
  if (!d.stack) return bus.id
  const m = bus.id.match(/^bay(\d)h(\d)(Local|Card)$/)
  if (m) {
    const kind = d.stack.bays[m[1] - 1]?.[m[2] - 1] ?? ''
    return (
      position('bay' + m[1] + 'h' + m[2]) +
      ' · ' +
      (['ui', 'cv', 'trs', 'led'].includes(kind)
        ? kind.toUpperCase()
        : kind.charAt(0).toUpperCase() + kind.slice(1)) +
      (m[3] === 'Card' ? ' storage' : ' local')
    )
  }
  if (/^bay\d$/.test(bus.id)) return 'Bay ' + bus.id.slice(3)
  return (
    {
      root: 'Base switch',
      cards: 'Base storage',
      sharedData: 'Shared MCU data',
      stream: 'Codec audio',
    }[bus.id] ?? bus.id
  )
}
