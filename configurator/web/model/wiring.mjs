import {busPaths, visible} from './paths.mjs'
const unique = items => [...new Set(items)]
const nativePorts = p => p?.ports.filter(port => port.native) ?? []
const available = p => p?.wiring?.pins ?? unique(nativePorts(p).flatMap(port => Object.values(port.native).flat()))
const normalize = pins => Object.fromEntries(Object.entries(pins).map(([k,v]) => [k.toLowerCase(),v]))
const endpoint = (p,c) => p?.ports.find(port => port.id === c.port)
const signalsFor = port => port?.signals ?? (port?.address ? ['sda','scl'] : [])

export function choices(d, resolved, c) {
  const b = d.buses.find(b => b.id === c.bus)
  const port = endpoint(resolved.get(c.component), c)
  return {
    signals: signalsFor(port), pins: available(resolved.get(b?.controller)),
    addresses: port?.address?.choices ?? [], method: port?.address?.method ?? '',
    locked: d.locks.filter(l => l.connection === c.id).map(l => l.signal)
  }
}

function implementations(p, type, pins, peer, codec) {
  const result = []
  if (type === 'i2c') {
    for (const port of nativePorts(p))
      if (port.native.sda.includes(pins.sda) && port.native.scl.includes(pins.scl))
        result.push({resource:port.id, mode:'native'})
  }
  for (const route of p?.wiring?.routes ?? []) {
    if (route.bus !== type) continue
    const expected = normalize(route.pins)
    // GPIO chip select can vary independently of the SPI controller.
    if (!Object.keys(pins).every(k => (type === 'spi' && k === 'cs' && !expected.cs) || expected[k] === pins[k])) continue
    if (!Object.keys(expected).every(k => pins[k] === expected[k])) continue
    if (codec && route.peerPins) continue
    if (type === 'tdm' && !codec && !Object.keys(pins).every(k => peer[k] === route.peerPins?.[k])) continue
    result.push(route)
  }
  return result.sort((a,b) => Number(a.mode === 'pio') - Number(b.mode === 'pio'))
}

export function checkWiring(d, resolved) {
  const wiringIssues = [], routes = [], fixed = [], deferred = []
  const issue = (code,message) => wiringIssues.push({code,message})
  const paths = busPaths(d,resolved,issue)
  const claims = new Map(), endpoints = new Set(), addresses = new Map()
  const shared = new Map(), resources = new Map()
  for (const [component,p] of resolved)
    for (const pin of p.wiring?.reserved ?? []) fixed.push(component + ' reserves ' + pin)

  function claim(board, pin, net, label) {
    const key = board + '.' + pin
    const previous = claims.get(key)
    if (previous && previous.net !== net)
      issue('pin-conflict', key + ' is used by both ' + previous.label + ' and ' + label)
    else claims.set(key,{net,label})
    const p = resolved.get(board)
    if (!available(p).includes(pin) || p?.wiring?.reserved.includes(pin)) {
      issue('unavailable', key + ' is unavailable for ' + label)
      return false
    }
    return true
  }
  for (const b of d.buses) {
    if (!d.connections.some(c => c.bus === b.id)) issue('empty-bus', b.id + ' needs a participant')
    if (resolved.get(b.controller)?.type !== 'board')
      issue('controller', b.id + ' needs a physical controller board')
    if (b.type === 'tdm' && b.controller !== d.primary)
      issue('clock', b.id + ' must take BCLK and FS from the primary board')
  }
  for (const lock of d.locks) {
    const c = d.connections.find(c => c.id === lock.connection)
    if (!c || !Object.hasOwn(c.pins,lock.signal))
      issue('lock', lock.connection + ' has no assigned ' + lock.signal + ' to lock')
  }
  for (const c of d.connections) {
    const b = d.buses.find(b => b.id === c.bus)
    const port = endpoint(resolved.get(c.component), c)
    const name = c.component + '.' + c.port
    const route = {connection:c.id, mode:'incomplete'}
    routes.push(route)
    if (!b || !port || port.bus !== b.type || port.role === 'controller' || b.controller === c.component) {
      issue('participant', c.id + ' needs a compatible bus and endpoint for ' + name)
      continue
    }
    if (endpoints.has(name)) issue('duplicate', name + ' is connected twice')
    endpoints.add(name)
    const p = resolved.get(b.controller)
    const pins = normalize(c.pins), peer = normalize(c.peerPins ?? {})
    const signals = signalsFor(port).map(s => s.toLowerCase())
    const path = paths.get(b.id)
    const root = path.root
    const codec = port.role === 'codec'
    const tdm = b.type === 'tdm' && !codec
    if (b.type === 'tdm') deferred.push(root + ' slot allocation and clock timing')
    if (tdm) {
      if (!['bclk','fs','data'].every(k => signals.includes(k)) || resolved.get(c.component).type !== 'board')
        issue('tdm-peer', name + ' needs a peer board with BCLK, FS and data')
      if (c.clock !== 'follower') issue('clock', name + ' must follow BCLK and FS from ' + b.controller)
    } else if (c.clock || c.peerPins) issue('unexpected', name + ' has TDM fields on ' + b.type)
    if (port.address) {
      const rule = port.address
      if (c.address !== undefined && !rule.choices?.includes(c.address))
        issue('address', name + ' cannot select address ' + c.address)
      const address = rule.fixed ?? c.address
      if (address !== undefined) {
        const entries = addresses.get(address) ?? []
        for (const other of entries) {
          if (visible(path,other.path))
            issue('address-conflict', b.id + ' address 0x' + address.toString(16) +
              ' is shared by ' + other.name + ' and ' + name)
        }
        entries.push({name,path})
        addresses.set(address,entries)
      }
    } else if (c.address !== undefined) issue('address', name + ' has no I²C address')
    let valid = true
    for (const [signal,pin] of Object.entries(pins)) {
      const label = name + '.' + signal.toUpperCase()
      const net = b.type === 'spi' && signal === 'cs' ? c.id + ':cs' : root + '.' + signal
      if (shared.has(net) && shared.get(net) !== pin)
        issue('split-bus', net + ' must use one pin across participants')
      shared.set(net,pin)
      if (!claim(b.controller,pin,net,label)) valid = false
    }
    if (tdm) for (const [signal,pin] of Object.entries(peer))
      if (!claim(c.component,pin,b.id + '.' + signal,name + '.' + signal)) valid = false
    if (signals.some(k => !Object.hasOwn(pins,k) || (tdm && !Object.hasOwn(peer,k)))) {
      issue('missing-signal', name + ' needs ' + signals.join(', ') + (tdm ? ' at both ends' : ''))
      continue
    }
    const exact = map => Object.keys(map).length === signals.length &&
      Object.keys(map).every(k => signals.includes(k.toLowerCase()))
    const matches = valid && exact(c.pins) && (!tdm || exact(c.peerPins))
      ? implementations(p,b.type,pins,peer,codec) : []
    const best = matches.find(candidate => {
      const owner = resources.get(b.controller + '.' + candidate.resource)
      return candidate.mode === 'pio' || !owner || owner === root
    }) ?? matches[0]
    route.mode = best?.mode ?? 'unsupported'
    if (!best) {
      issue('unsupported', name + ' has no declared implementation for this signal group')
      continue
    }
    route.resource = best.resource
    if (best.mode === 'native') {
      const key = b.controller + '.' + best.resource
      if (resources.has(key) && resources.get(key) !== root)
        issue('resource', key + ' cannot serve separate buses')
      resources.set(key,root)
      fixed.push(root + ' uses ' + key)
    } else deferred.push(root + ' requires PIO for ' + best.resource + ' (state machines and instruction space)')
    deferred.push(root + ' DMA and IRQ allocation')
  }
  return {wiringIssues,routes,fixed:unique(fixed),deferred:unique(deferred)}
}
