// Display the declared path even when a draft has a missing or circular link.
export function busPath(d, bus) {
  const parts = [],
    seen = new Set()
  while (bus?.via) {
    if (seen.has(bus.id)) {
      parts.unshift('Loop')
      break
    }
    seen.add(bus.id)
    const link = d.connections.find((c) => c.id === bus.via.connection)
    parts.unshift(
      (link?.component ?? bus.via.connection) + ' channel ' + bus.via.channel,
    )
    bus = d.buses.find((b) => b.id === link?.bus)
  }
  if (parts.length) parts.unshift(bus?.id ?? 'Missing bus')
  return parts.join(' → ')
}
