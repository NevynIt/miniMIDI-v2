import {factoryPath, sources} from './factory.mjs'
import {designV1, requireThat} from './schema.mjs'

const byId = items => new Map(items.map(item => [item.id,item]))
const copy = value => JSON.parse(JSON.stringify(value))

// A forest over a flat electrical graph. Membership never changes net identity.
export function checkAssembly(d) {
  const groups = byId(d.groups), components = byId(d.components), buses = byId(d.buses)
  const owners = new Map()
  for (const g of groups.values()) {
    requireThat(!components.has(g.id),g.id,'distinct group and component IDs')
    for (const id of g.components) requireThat(components.has(id),id,'existing component')
    for (const id of g.groups) requireThat(groups.has(id),id,'existing group')
    for (const id of [...g.components,...g.groups]) {
      requireThat(!owners.has(id),id,'one parent group')
      owners.set(id,g)
    }
  }
  const done = new Set()
  for (const g of groups.values()) {
    const path = new Set()
    for (let node = g; node && !done.has(node); node = owners.get(node.id)) {
      requireThat(!path.has(node),node.id,'acyclic groups (cycle detected)')
      path.add(node)
    }
    for (const node of path) done.add(node)
    for (const port of g.ports) {
      const bus = buses.get(port.bus)
      requireThat(bus && (g.components.includes(bus.controller) ||
        g.groups.some(id => groups.get(id).ports.some(p => p.bus === bus.id))),
        g.id + '.' + port.id,'bus controlled inside group or exposed by child')
    }
  }
  const seen = new Set()
  const links = byId(d.connections)
  for (const w of d.assembly) {
    const key = w.connection + '.' + w.signal
    requireThat(!seen.has(key) && Object.hasOwn(links.get(w.connection)?.pins ?? {},w.signal),
      key,'unique progress for assigned signal')
    seen.add(key)
  }
  return d
}

function checked(d) {
  designV1(d,'$')
  return checkAssembly(d)
}

export function addGroup(d,group) {
  return checked(copy({...d,groups:[...d.groups,group]}))
}

export function extractGroup(design,id) {
  const d = copy(checked(design))
  const groups = byId(d.groups)
  requireThat(groups.has(id),id,'existing group')
  const included = new Set([id]), members = new Set()
  for (const key of included) {
    const group = groups.get(key)
    for (const child of group.groups) included.add(child)
    for (const component of group.components) members.add(component)
  }
  d.name = groups.get(id).name
  d.groups = d.groups.filter(g => included.has(g.id))
  d.components = d.components.filter(c => members.has(c.id))
  for (const c of d.components) if (c.usb && !members.has(c.usb.processor)) delete c.usb
  if (!members.has(d.primary)) d.primary = null
  d.buses = d.buses.filter(b => members.has(b.controller))
  const buses = byId(d.buses)
  d.connections = d.connections.filter(c => members.has(c.component) && buses.has(c.bus))
  const retained = new Set(d.connections.map(c => c.bus))
  for (const group of d.groups)
    for (const port of group.ports) retained.add(port.bus)
  d.buses = d.buses.filter(b => retained.has(b.id))
  const links = byId(d.connections)
  for (const field of ['locks','assembly']) d[field] = d[field].filter(w => links.has(w.connection))
  // The receiving assembly has its own devices and needs a fresh test.
  if (d.extensions?.verification) delete d.extensions.verification
  for (const w of d.assembly) w.verification = 'unverified'
  return checked(d)
}

export function instantiate(target,source,id,root) {
  const d = copy(checked(target)), part = extractGroup(source,id)
  const fields = ['groups','components','buses','connections']
  const used = new Set(fields.flatMap(field => d[field].map(item => item.id)))
  requireThat(!used.has(root),root,'unused instance ID')
  used.add(root)
  function rename(items) {
    const names = new Map()
    for (const item of items) {
      const base = root + '-' + item.id
      let fresh = base, n = 2
      while (used.has(fresh)) fresh = base + '-' + n++
      used.add(fresh)
      names.set(item.id,fresh)
      item.id = fresh
    }
    return names
  }
  const origins = sources(part)
  const groups = rename(part.groups.filter(g => g.id !== id))
  part.groups.find(g => g.id === id).id = root
  const components = rename(part.components), buses = rename(part.buses), links = rename(part.connections)
  for (const g of part.groups) {
    g.components = g.components.map(key => components.get(key))
    g.groups = g.groups.map(key => groups.get(key))
    for (const p of g.ports) p.bus = buses.get(p.bus)
  }
  for (const c of part.components) if (c.usb) c.usb.processor = components.get(c.usb.processor)
  for (const b of part.buses) {
    b.controller = components.get(b.controller)
    if (b.via) {
      requireThat(links.has(b.via.connection),b.id,'mux inside reusable group')
      b.via.connection = links.get(b.via.connection)
    }
  }
  for (const c of part.connections) {
    c.component = components.get(c.component)
    c.bus = buses.get(c.bus)
  }
  for (const field of fields) d[field].push(...part[field])
  if (d.primary === null && part.primary) d.primary = components.get(part.primary)
  for (const lock of part.locks) d.locks.push({...lock,connection:links.get(lock.connection)})
  // Carry the recipe and the ID translation, never a trusted "connected" bit.
  for (const source of origins) {
    const translate = (field,map) => Object.fromEntries(
      (source[field] ? Object.entries(source[field]) : [...map.keys()].map(id => [id,id]))
        .filter(([,id]) => map.has(id)).map(([old,id]) => [old,map.get(id)]))
    const instance = {...source,components:translate('components',components),
      buses:translate('buses',buses),connections:translate('connections',links)}
    if (Object.keys(instance.connections).length) (d.factoryCopies ??= []).push(instance)
  }
  for (const w of part.assembly)
    if (w.colour) updateProgress(d,links.get(w.connection),w.signal,{colour:w.colour})
  normalizeAssembly(d)
  return checked(d)
}

// Bind physical evidence to both endpoints, including controller and peer pins.
export function endpoint(d,id,signal,lock = false) {
  const c = d.connections.find(c => c.id === id)
  if (!c || !Object.hasOwn(c.pins,signal)) return null
  const b = d.buses.find(b => b.id === c.bus)
  const profile = key => d.components.find(item => item.id === key)?.profile
  // Preserve simple I²C keys. Locks bind wiring independently of protocol settings.
  const path = []
  if (!lock && (b?.type !== 'i2c' || c.address !== undefined || c.clock !== undefined))
    path.push([b?.type,c.address,c.clock])
  const seen = new Set()
  let bus = b
  while (bus?.via && !seen.has(bus.id)) {
    seen.add(bus.id)
    const mux = d.connections.find(link => link.id === bus.via.connection)
    path.push([bus.via.connection,bus.via.channel,mux?.component,mux?.port,mux?.pins[signal]])
    bus = d.buses.find(item => item.id === mux?.bus)
    if (!lock) path.push([profile(mux?.component),mux?.address,mux?.peerPins?.[signal],
      mux?.bus,bus?.type,bus?.controller,profile(bus?.controller)])
  }
  return JSON.stringify([c.bus,b?.controller,profile(b?.controller),c.pins[signal],
    c.component,profile(c.component),c.port,c.peerPins?.[signal],signal,...path])
}

export function wireState(d,id,signal) {
  const row = d.assembly.find(w => w.connection === id && w.signal === signal)
  const key = endpoint(d,id,signal)
  const current = row && row.endpoint === key
  // Older manual marks described physical pins only. Preserve that assembly
  // progress on import, but do not migrate tests lacking route details.
  const legacyMark = row && !current && row.endpoint === endpoint(d,id,signal,true)
  const factory = factoryPath(d,id,signal,key,endpoint)
  return {colour:row?.colour ?? '',...(factory && {factory:true}),
    connected:factory || !!((current || legacyMark) && !row.factory && row.connected),
    verification:current ? row.verification : 'unverified'}
}

export function evidenceRoute(d, component, resolved) {
  const board = d.components.find((c) => c.id === component)
  if (!board) return null
  const profile = resolved?.get(component)
  const buses = new Set(
    d.buses.filter((b) => b.controller === component).map((b) => b.id),
  )
  const links = d.connections.filter(
    (c) => c.component === component || buses.has(c.bus),
  )
  return JSON.stringify([
    component,
    profile?.id ?? board.profile,
    profile?.revision ?? board.revision,
    board.usb,
    board.usbMode,
    d.primary,
    resolved?.get(d.primary)?.revision ?? d.components.find(c => c.id === d.primary)?.revision,
    ...links.map((c) => [
      c.id,
      c.bus,
      c.port,
      c.clock,
      c.address,
      c.peerPins,
      Object.keys(c.pins)
        .sort()
        .map(s => wireState(d,c.id,s).connected ? endpoint(d,c.id,s) : ['pending',endpoint(d,c.id,s)]),
    ]),
  ])
}

// Only normalize the assembly ledger. Never overwrite edits with the recipe.
export function normalizeAssembly(d) {
  const rows = []
  for (const c of d.connections) for (const signal of Object.keys(c.pins)) {
    const state = wireState(d,c.id,signal)
    if (state.factory || d.assembly.some(w => w.connection === c.id && w.signal === signal))
      rows.push({connection:c.id,signal,endpoint:endpoint(d,c.id,signal),...state})
  }
  d.assembly = rows
  // Drop observations on the first edit, even if a later edit restores the wiring.
  const data = d.extensions?.verification
  if (data?.version === 1 && Array.isArray(data.records)) {
    const records = data.records.filter(r => {
      if (r?.route && r.route === evidenceRoute(d,r.component)) return true
      if (r && r.test !== 'manual') {
        const links = new Set(d.connections.filter(c => c.component === r.component).map(c => c.id))
        for (const w of rows) if (links.has(w.connection)) w.verification = 'unverified'
      }
      return false
    })
    if (records.length !== data.records.length)
      d.extensions = {...d.extensions,verification:{version:1,records}}
  }
  return d
}

export function recordVerification(d,connection,signal,verification) {
  requireThat(['failed','verified','unverified'].includes(verification),connection,'verification result')
  updateProgress(d,connection,signal,{})
  d.assembly.at(-1).verification = verification
}

export function updateProgress(d,connection,signal,value) {
  const key = endpoint(d,connection,signal)
  requireThat(key && value && Object.keys(value).every(k => ['colour','connected'].includes(k)),
    connection,'assigned signal and manual fields only')
  const state = wireState(d,connection,signal)
  d.assembly = d.assembly.filter(w => w.connection !== connection || w.signal !== signal)
  d.assembly.push({connection,signal,endpoint:key,...state,...value,...(state.factory && {connected:true})})
}

export function reconcile(previous,next) {
  const d = copy(next)
  for (const l of previous.locks) {
    const old = endpoint(previous,l.connection,l.signal,true)
    requireThat(!old || old === endpoint(d,l.connection,l.signal,true),l.connection,'unlock before rewiring')
  }
  normalizeAssembly(d)
  return checked(d)
}

export function removeConnection(d,id) {
  return reconcile(d,{...d,connections:d.connections.filter(c => c.id !== id)})
}
