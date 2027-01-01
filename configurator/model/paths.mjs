// One physical controller net per root. Each switch can select one channel.
// Two devices can coexist on the active path unless their selections disagree.
export function visible(a,b) {
  if (a.root !== b.root) return false
  for (const [link,channel] of a.selections)
    if (b.selections.has(link) && b.selections.get(link) !== channel) return false
  return true
}

export function busPaths(d,resolved,issue) {
  const buses = new Map(d.buses.map(b => [b.id,b]))
  const links = new Map(d.connections.map(c => [c.id,c]))
  const paths = new Map()
  for (const start of d.buses) {
    const selections = new Map(), seen = new Set()
    let bus = start
    while (bus.via) {
      const {connection,channel} = bus.via
      if (seen.has(bus.id)) {
        issue('mux-cycle',start.id + ' loops through ' + bus.id)
        break
      }
      seen.add(bus.id)
      const link = links.get(connection)
      const parent = buses.get(link?.bus)
      const port = resolved.get(link?.component)?.ports.find(p => p.id === link.port)
      if (bus.type !== 'i2c' || parent?.type !== 'i2c' || !port?.channels) {
        issue('mux-path',bus.id + ' needs an upstream I²C switch connection at ' + connection)
        break
      }
      if (channel >= port.channels)
        issue('mux-channel',bus.id + ' requires channel 0 through ' + (port.channels-1) + ' on ' + connection)
      if (bus.controller !== parent.controller)
        issue('mux-controller',bus.id + ' must use ' + parent.controller + ' like ' + parent.id)
      // Base firmware closes a bay's previous height switch before opening another.
      // Keep the switches themselves visible to detect duplicate strap addresses.
      if (resolved.get(parent.controller)?.wiring?.oneSwitchAtATime)
        selections.set('switch:' + parent.id,connection)
      selections.set(connection,channel)
      bus = parent
    }
    paths.set(start.id,{root:bus.id,selections})
  }
  return paths
}
