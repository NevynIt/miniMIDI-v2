import {flexibleGroups, physicalRoutes} from './pio.mjs'
import {normalizeAssembly, checkAssembly, updateProgress, reconcile, wireState} from './assembly.mjs'
export {addGroup, extractGroup, instantiate, wireState, reconcile, removeConnection} from './assembly.mjs'
import {choices, checkWiring} from './wiring.mjs'
import {load, dump, CORE_SCHEMA} from '../vendor/js-yaml.mjs'
import {profileV1, designV1, requireThat} from './schema.mjs'

export function validate(value, kind = value?.kind) {
  requireThat(['hardware-profile', 'hardware-design'].includes(kind), 'kind', 'hardware-profile or hardware-design')
  requireThat(value?.kind === kind, "kind", kind)
  const schema = kind === 'hardware-profile' ? profileV1 : designV1
  schema(value, '$')
  if (kind === 'hardware-design') checkAssembly(value)
  return value
}

export function read(text, kind) {
  requireThat(typeof text === 'string', '$', 'YAML text')
  const value = validate(load(text, {schema: CORE_SCHEMA}), kind)
  return value.kind === 'hardware-design' ? normalizeAssembly(value) : value
}

export function write(value) {
  validate(value)
  return dump(value.kind === 'hardware-design' ? normalizeAssembly({...value}) : value, {schema: CORE_SCHEMA, noRefs: true, lineWidth: -1})
}

// No mutation. Resolve against only the supplied active library.
export function inspect(design, profiles) {
  validate(design, 'hardware-design')
  const latest = new Map()
  const revisions = new Set()
  for (const p of profiles) {
    validate(p, 'hardware-profile')
    const key = p.id + '@' + p.revision
    requireThat(!revisions.has(key), key, 'unique catalogue revision')
    revisions.add(key)
    if ((latest.get(p.id)?.revision ?? 0) < p.revision) latest.set(p.id, p)
  }
  const issues = []
  const resolved = new Map()
  const warnings = []
  if (!design.components.some(c => c.id === design.primary))
    issues.push({code: 'missing-primary', component: design.primary})
  for (const c of design.components) {
    const p = latest.get(c.profile)
    if (!p) {
      issues.push({code: 'missing-profile', component: c.id, profile: c.profile})
      continue
    }
    resolved.set(c.id, p)
    if (p.revision !== c.revision)
      warnings.push({component: c.id, profile: p.id, saved: c.revision, current: p.revision})
    if (c.id === design.primary && p.type === 'peripheral')
      issues.push({code: 'invalid-primary', component: c.id})
    for (const port of p.ports) {
      if (port.role === 'controller') continue
      const link = design.connections.find(l => l.component === c.id && l.port === port.id)
      if (!link) issues.push({code: 'unconnected', component: c.id, port: port.id})
      if (port.address?.choices && link?.address === undefined)
        issues.push({code: 'choose-address', component: c.id, port: port.id})
    }
  }
  const report = checkWiring(design, resolved)
  issues.push(...report.wiringIssues)
  return {...report, resolved, warnings, issues, incomplete: issues.length > 0}
}

export function describe(issue) {
  return issue.message ?? [issue.component, issue.port, issue.code.replaceAll('-', ' '), issue.profile].filter(Boolean).join(' · ')
}

function connection(d,id) {
  const c = d.connections.find(c => c.id === id)
  requireThat(c,id,'existing connection')
  return c
}

export function options(d,profiles,id) {
  return structuredClone(choices(d,inspect(d,profiles).resolved,connection(d,id)))
}

export function edit(design,{type,connection:id,signal,value}) {
  // YAML aliases must not make one manual edit change another participant.
  const d = JSON.parse(JSON.stringify(validate(design,'hardware-design')))
  const c = connection(d,id)
  const matches = l => l.connection === id && l.signal === signal
  if (type === 'progress') {
    updateProgress(d,id,signal,value)
  } else if (type === 'group') {
    for (const [key,pin] of Object.entries(value)) {
      requireThat(!Object.hasOwn(c.pins,key) && !d.locks.some(l => l.connection === id && l.signal === key),id,'open signal')
      c.pins[key] = pin
    }
  } else if (type === 'lock') {
    requireThat(typeof value === 'boolean' && Object.hasOwn(c.pins,signal),id,'assigned signal and boolean')
    d.locks = d.locks.filter(l => !matches(l))
    if (value) d.locks.push({connection:id,signal})
  } else if (type === 'address') {
    if (value === null) delete c.address
    else c.address = value
  } else {
    requireThat(type === 'pin' && typeof signal === 'string' && !d.locks.some(matches),id,'unlocked pin')
    if (value === null) delete c.pins[signal]
    else c.pins[signal] = value
  }
  return reconcile(design,d)
}

export function proposals(d,profiles) {
  const {resolved,issues} = inspect(d,profiles)
  // A proposal must remove at least one issue. Avoid probing every pin on a complete stack.
  if (!issues.length) return []
  const existing = new Set(issues.map(describe))
  const result = []
  function offer(action,message) {
    let candidate
    try {
      candidate = edit(d,action)
    } catch (error) {
      // A locked downstream wire can also constrain the upstream mux.
      if (error instanceof TypeError && error.message.endsWith('unlock before rewiring')) return
      throw error
    }
    const {issues:next,routes} = inspect(candidate,profiles)
    const resource = routes.find(r => r.connection === action.connection)?.resource
    if (next.length < issues.length && next.every(i => existing.has(describe(i))))
      result.push({action,message,resource})
  }
  for (const c of d.connections) {
    const {signals,pins,addresses,method,locked} = choices(d,resolved,c)
    if (signals.filter(k => !Object.hasOwn(c.pins,k)).length > 1) {
      const bus = d.buses.find(b => b.id === c.bus)
      const board = resolved.get(bus?.controller)
      const tuples = (board?.wiring?.routes ?? []).filter(r => r.bus === bus?.type).map(r => r.pins)
      if (bus?.type === 'i2c') {
        for (const {native} of board?.ports ?? []) {
          if (!native) continue
          for (const sda of native.sda)
            for (const scl of native.scl) tuples.push({sda,scl})
        }
      }
      tuples.push(...physicalRoutes(board?.wiring,bus?.type),
        ...flexibleGroups(board?.wiring,bus?.type,signals,c.pins))
      const seen = new Set()
      for (const tuple of tuples) {
        const freeCS = bus.type === 'spi' && !tuple.cs
        for (const cs of freeCS ? pins : [null]) {
          const value = Object.fromEntries(signals.map(k => [k,tuple[k.toLowerCase()] ?? (k.toLowerCase() === 'cs' ? cs : null)]))
          if (!Object.values(value).every(Boolean)) continue
          const key = Object.values(value).join(',')
          if (seen.has(key)) continue
          seen.add(key)
          if (Object.entries(c.pins).some(([k,pin]) => value[k] !== pin)) continue
          for (const key of Object.keys(c.pins)) delete value[key]
          if (locked.some(key => Object.hasOwn(value,key))) continue
          offer({type:'group',connection:c.id,value}, c.component + ' → ' + Object.values(value).join(', '))
        }
      }
    }
    for (const signal of signals) {
      if (locked.includes(signal)) continue
      for (const value of pins) {
        if (value === c.pins[signal]) continue
        offer({type:'pin',connection:c.id,signal,value}, c.component + ' ' + signal + ' → ' + value)
      }
    }
    for (const value of addresses)
      offer({type:'address',connection:c.id,value}, c.component + ' → 0x' + value.toString(16) + ' using ' + method)
  }
  const moves = ({action:a}) => Number(a.type === 'pin' && wireState(d,a.connection,a.signal).connected)
  return result.sort((a,b) => moves(a) - moves(b))
}
