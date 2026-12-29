// Device commands come from the diagnostic firmware, never from project YAML.
import {
  endpoint,
  recordVerification,
  updateProgress,
  wireState,
} from '../model/assembly.mjs'

const equalPins = (actual, expected) =>
  actual &&
  Object.keys(actual).length === Object.keys(expected).length &&
  Object.entries(expected).every(([key, value]) => actual[key] === value)
const wires = (links) =>
  links.flatMap((c) =>
    Object.keys(c.pins)
      .sort()
      .map((signal) => [c.id, signal]),
  )
const connected = (d, links) =>
  wires(links).every(([id, s]) => wireState(d, id, s).connected)

// Match physical roles, including both ends and the clock direction. A name from
// a file, or a plausible set of consecutive pins, cannot select a diagnostic.
export function diagnosticPlan(d, check) {
  const tests = []
  const primary = check.resolved.get(d.primary)
  if (primary?.id !== 'weactR9' || primary.revision !== 1) return tests
  const part = (id, type) => {
    const p = check.resolved.get(id)
    return p?.id === type && p.revision === 1
  }
  for (const bus of d.buses) {
    if (bus.controller !== d.primary || bus.via) continue
    const links = d.connections.filter((c) => c.bus === bus.id)
    const [screen] = links
    if (
      bus.type === 'i2c' &&
      links.length === 1 &&
      part(screen.component, 'oled') &&
      screen.port === 'display' &&
      screen.clock === undefined &&
      !screen.peerPins &&
      (screen.address ?? 60) === 60 &&
      check.resolved
        .get(screen.component)
        .ports.some(
          (p) =>
            p.id === 'display' && p.bus === 'i2c' && p.address?.fixed === 60,
        ) &&
      equalPins(screen.pins, { sda: 'GP36', scl: 'GP37' })
    ) {
      tests.push({ id: 'oled', component: screen.component, links })
    }
    const lane = (role, data) => {
      const expected = { bclk: 'GP8', fs: 'GP9', data }
      return links.find(
        (c) =>
          part(c.component, 'ydR9') &&
          c.port === role &&
          c.clock === 'follower' &&
          c.address === undefined &&
          equalPins(c.pins, expected) &&
          equalPins(c.peerPins, expected),
      )
    }
    if (bus.type === 'tdm' && links.length === 2) {
      const rx = lane('receive', 'GP4'),
        tx = lane('send', 'GP5')
      if (rx && tx && rx.component === tx.component)
        tests.push({ id: 'tdm', component: rx.component, links: [rx, tx] })
    }
  }
  for (const t of tests) {
    t.ready = connected(d, t.links)
    t.problem =
      check.issues.some((i) => i.code !== 'unconnected') ||
      check.warnings.some(
        (w) => w.component === t.component || w.component === d.primary,
      )
        ? 'Resolve the wiring or profile warnings in Design & components before testing.'
        : !t.ready
          ? 'Confirm the physical wiring before testing.'
          : ''
  }
  return tests
}

export function confirmLeads(d, test) {
  const next = structuredClone(d)
  for (const [id, s] of wires(test.links))
    updateProgress(next, id, s, { connected: true })
  return next
}

function scope(d, check, component) {
  const profile = check.resolved.get(component)
  if (!profile) return null
  const board = d.components.find((c) => c.id === component)
  const buses = new Set(
    d.buses.filter((b) => b.controller === component).map((b) => b.id),
  )
  const links = d.connections.filter(
    (c) => c.component === component || buses.has(c.bus),
  )
  return JSON.stringify([
    component,
    profile.id,
    profile.revision,
    board.usb,
    board.usbMode,
    d.primary,
    check.resolved.get(d.primary)?.revision,
    ...links.map((c) => [
      c.id,
      c.bus,
      c.port,
      c.clock,
      c.address,
      c.peerPins,
      Object.keys(c.pins)
        .sort()
        .map((s) => endpoint(d, c.id, s)),
    ]),
  ])
}

export function observations(d, check) {
  const data = d.extensions?.verification
  if (data?.version !== 1 || !Array.isArray(data.records)) return []
  const plan = diagnosticPlan(d, check)
  return data.records.filter((row) => {
    if (
      !row ||
      !['manual', 'oled', 'tdm'].includes(row.test) ||
      !['passed', 'failed', 'acknowledged'].includes(row.result) ||
      typeof row.at !== 'string' ||
      typeof row.detail !== 'string' ||
      !row.route ||
      row.route !== scope(d, check, row.component)
    )
      return false
    return (
      row.test === 'manual' ||
      plan.some(
        (t) => t.id === row.test && t.component === row.component && !t.problem,
      )
    )
  })
}

// Invalidate the entire bus result if any tested endpoint is edited or disconnected.
// Keep the independent assembly declaration, including fixed PCB paths.
export function reconcileChecks(d, check) {
  const data = d.extensions?.verification
  if (data?.version !== 1 || !Array.isArray(data.records)) return d
  const current = observations(d, check)
  if (current.length === data.records.length) return d
  const next = structuredClone(d)
  for (const row of data.records) {
    if (!row || row.test === 'manual' || current.includes(row)) continue
    for (const w of next.assembly)
      if (
        next.connections.some(
          (c) => c.id === w.connection && c.component === row.component,
        )
      )
        w.verification = 'unverified'
  }
  next.extensions.verification = { version: 1, records: current }
  return next
}

function store(d, check, entry) {
  const records = observations(d, check).filter(
    (r) => r.component !== entry.component || r.test !== entry.test,
  )
  if (entry.result)
    records.push({ ...entry, route: scope(d, check, entry.component) })
  d.extensions = { ...d.extensions, verification: { version: 1, records } }
  return d
}

export function manualCheck(
  d,
  check,
  component,
  result,
  detail,
  disabled = false,
) {
  if (
    !check.resolved.has(component) ||
    !['passed', 'failed', null].includes(result)
  )
    throw Error('Choose a component and an observation.')
  if (result && !detail.trim()) throw Error('Describe what you checked.')
  return store(structuredClone(d), check, {
    component,
    test: 'manual',
    source: 'operator',
    result,
    detail: detail.trim().slice(0, 240),
    at: new Date().toISOString(),
    disabled: result === 'failed' && disabled,
  })
}

export function validateReply(reply, name) {
  if (!reply || reply.cmd !== name || typeof reply.ok !== 'boolean')
    throw Error('Unexpected diagnostic reply.')
  if (name === 'tdm') {
    const { frames, errors, ok } = reply
    if (
      !Number.isInteger(frames) ||
      frames < 0 ||
      frames > 128 ||
      !Number.isInteger(errors) ||
      errors < 0 ||
      errors > 4224 ||
      ok !== (frames === 128 && errors === 0)
    )
      throw Error('Invalid TDM counters.')
  }
  return reply
}

export function applyMeasurement(d, check, measurement, source = 'serial') {
  const { test, at, alpha, charlie } = measurement
  const step = diagnosticPlan(d, check).find((t) => t.id === test)
  if (!step || step.problem)
    throw Error(
      step?.problem || 'These results do not match the declared wiring.',
    )
  if (typeof at !== 'string' || !Number.isFinite(Date.parse(at)))
    throw Error('Missing test time.')
  validateReply(alpha, test)
  const next = structuredClone(d)
  let result, detail
  if (test === 'oled') {
    result = alpha.ok ? 'acknowledged' : 'failed'
    detail = alpha.ok
      ? 'OLED acknowledged the writes at 0x3C. Check the image separately.'
      : 'The display did not acknowledge the complete pattern at 0x3C.'
  } else {
    validateReply(charlie, 'tdm')
    result = alpha.ok && charlie.ok ? 'passed' : 'failed'
    const counts = (r) => r.frames + '/128 frames, ' + r.errors + ' errors'
    detail =
      'Alpha received ' +
      counts(alpha) +
      '. Charlie received ' +
      counts(charlie) +
      '.'
  }
  for (const [id, s] of wires(step.links))
    recordVerification(next, id, s, result === 'failed' ? 'failed' : 'verified')
  return store(next, check, {
    test,
    component: step.component,
    result,
    detail,
    source,
    at: new Date(at).toISOString(),
  })
}

export function importReport(d, check, report) {
  if (
    report?.kind !== 'minimidi-wired-r9' ||
    report.version !== 1 ||
    report.build !== 'H28' ||
    !Array.isArray(report.measurements) ||
    !report.measurements.length ||
    report.measurements.length > 2 ||
    new Set(report.measurements.map((m) => m?.test)).size !==
      report.measurements.length
  )
    throw Error('Choose a Wired R9 diagnostic report.')
  return report.measurements.reduce(
    (next, m) => applyMeasurement(next, check, m, 'report'),
    d,
  )
}
