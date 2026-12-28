import {load, dump, CORE_SCHEMA} from '../vendor/js-yaml.mjs'
import {profileV1, designV1, requireThat} from './schema.mjs'

export function validate(value, kind = value?.kind) {
  requireThat(['hardware-profile', 'hardware-design'].includes(kind), 'kind', 'hardware-profile or hardware-design')
  requireThat(value?.kind === kind, "kind", kind)
  const schema = kind === 'hardware-profile' ? profileV1 : designV1
  schema(value, '$')
  return value
}

export function read(text, kind) {
  requireThat(typeof text === 'string', '$', 'YAML text')
  return validate(load(text, {schema: CORE_SCHEMA}), kind)
}

export function write(value) {
  return dump(validate(value), {schema: CORE_SCHEMA, noRefs: true, lineWidth: -1})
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
      issues.push({code: 'unconnected', component: c.id, port: port.id})
      if (port.address?.choices)
        issues.push({code: 'choose-address', component: c.id, port: port.id})
    }
  }
  return {resolved, warnings, issues, incomplete: issues.length > 0}
}
