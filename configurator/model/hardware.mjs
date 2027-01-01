// Physical evidence, indexed separately from editable routing. No allocation happens here.
import { observations, reconcileChecks } from '../verification/model.mjs'
import { computeWiring } from '../inventory/compute-links.mjs'
import { computePlan } from './compute.mjs'
import { usbPCB } from './usb-pcb.mjs'
import { pads } from '../inventory/pads.mjs'
import { boards } from '../inventory/boards.mjs'
import { buildStack } from '../stack.mjs'
import { busPath } from '../bus-view.mjs'
import { inspect, validate, describe } from './index.mjs'

const families = {
  RP2350A: {
    cores: 2,
    nominalClockHz: 150000000,
    sramBytes: 532480,
    pioBlocks: 3,
    stateMachinesPerBlock: 4,
    instructionsPerBlock: 32,
    dmaChannels: 16,
    spiControllers: 2,
    i2cControllers: 2,
  },
  RP2040: {
    cores: 2,
    nominalClockHz: 125000000,
    sramBytes: 270336,
    pioBlocks: 2,
    stateMachinesPerBlock: 4,
    instructionsPerBlock: 32,
    dmaChannels: 12,
    spiControllers: 2,
    i2cControllers: 2,
  },
  'ESP32-S3': {
    cores: 2,
    pioBlocks: 0,
    availableMemory: 'measure after reserving system services',
  },
}
families.RP2350B = families.RP2350A
const boardPlatforms = new Map([
  ['pico', 'RP2040'],
  ['pico2', 'RP2350A'],
  ['weactR9', 'RP2350B'],
  ['ydR9', 'RP2040'],
  ['bench_zero', 'RP2040'],
  ['bench_pico', 'RP2040'],
  ['bench_pico2', 'RP2350A'],
  ['bench_z2350', 'RP2350A'],
  ['bench_zero_sides', 'RP2040'],
  ['bench_yd', 'RP2040'],
  ['bench_charlie', 'RP2040'],
  ['bench_weact', 'RP2350B'],
  ['bench_usbC', 'RP2350A'],
  ['bench_pi2040', 'RP2040'],
  ['bench_pi2350', 'RP2350B'],
  ['bench_pi2350_hat', 'RP2350B'],
  ['bench_linux', 'BCM2835'],
  ['bench_linux_hat', 'BCM2835'],
  ['bench_linux2', 'RP3A0'],
  ['bench_linux2_hat', 'RP3A0'],
  // These embedded Board guide profiles share a silicon budget only.
  // Board-specific wiring, memory, drivers and boot images remain separate.
  ...['zero', 'zeroM', 'feather', 'qt', 'pi2040', 'picoW', 'x2040', 'xplus', 'plus2040', 'zeroHost'].map(id => ['guide_' + id, 'RP2040']),
  ...['usbA', 'usbC', 'xiao', 'pads', 'strip', 'oled', 'display', 'geek',
      'z2350', 'z2350M', 'round', 'plus2350', 'pico2W', 'xHost'].map(id => ['guide_' + id, 'RP2350A']),
  ...['hat', 'pi2350', 'fruit'].map(id => ['guide_' + id, 'RP2350B']),
  ['guidePeer_pico', 'RP2040'],
  ['guidePeer_pico2', 'RP2350A'],
  ['guide_esp', 'ESP32-S3'],
  ['guide_sense', 'nRF52840'],
  ['guide_nano', 'ESP32-P4'],
  ['guide_tab', 'ESP32-P4'],
  ['guide_teensy', 'i.MX RT1062'],
  ['guide_linux', 'BCM2835'],
  ['guide_linux2', 'RP3A0'],
])
const refs = new Map(
  Object.entries({
    mux: ['U100'],
    eeprom: ['U101'],
    ui: ['U110'],
    oled: ['J1'],
    codec: ['U1'],
    pixel: ['D1', 'U110', 'JP111'],
    sd: ['J6'],
    rootMux: ['U100'],
    processing: ['U1', 'U100', 'U101'],
    wireless: ['U1', 'U100', 'U101'],
    cv: ['U1', 'U100', 'U101'],
    trs: ['U1', 'U100', 'U101'],
    led: ['U100', 'U101'],
    compute: ['U1', 'U2', 'U3', 'U4', 'U100', 'U101'],
    lane: ['J100'],
    base: ['U1'],
    baseTwo: ['U1'],
    compact: ['U1'],
  }),
)
const cpuBoards = new Set([
  'base',
  'baseTwo',
  'compact',
  'processing',
  'wireless',
  'cv',
  'trs',
  'compute',
])
const orderPins = (a, b) => a.localeCompare(b, 'en', { numeric: true })
export const packedBoard = (b) => ({
  name: b.name,
  tables: b.tables,
  sources: b.sources.map((file) => 'hardware/' + b.folder + '/' + file),
  parts: Object.fromEntries(
    b.parts.map((p) => [p.ref, [p.value, p.footprint, !!p.dnp, p.pins]]),
  ),
})
export function placements(d) {
  const list = []
  if (d.stack) {
    list.push({ id: 'Base', type: d.stack.base, bay: 0, height: 0 })
    d.stack.bays.forEach((row, i) =>
      row.forEach((type, h) =>
        list.push({
          id: 'bay' + (i + 1) + 'h' + (h + 1),
          type: type === 'audio' ? 'codec' : type,
          bay: i + 1,
          height: h + 1,
        }),
      ),
    )
  }
  for (const c of d.components) {
    if (!cpuBoards.has(c.profile)) continue
    if (
      d.stack &&
      (c.id === 'main' || list.some((p) => c.id === p.id + '-' + p.type))
    )
      continue
    list.push({ id: 'part-' + c.id, type: c.profile, instance: c.id })
  }
  return list
}
function referenceChanges(d, profiles) {
  if (!d.stack) return []
  const changes = []
  try {
    const { design: original } = buildStack(d.stack, profiles)
    for (const key of ['components', 'buses', 'connections']) {
      const current = new Map(d[key].map((item) => [item.id, item]))
      for (const row of original[key]) {
        const now = current.get(row.id)
        if (!now) changes.push('Missing ' + key + ' entry ' + row.id)
        else if (
          key === 'components' ? row.profile !== now.profile : !same(row, now)
        )
          changes.push('Changed ' + key + ' entry ' + row.id)
      }
    }
  } catch (e) {
    changes.push(e.message)
  }
  return changes
}
function same(a, b) {
  if (a === b) return true
  if (
    !a ||
    !b ||
    typeof a !== 'object' ||
    typeof b !== 'object' ||
    Array.isArray(a) !== Array.isArray(b)
  )
    return false
  return (
    Object.keys(a).length === Object.keys(b).length &&
    Object.keys(a).every((k) => Object.hasOwn(b, k) && same(a[k], b[k]))
  )
}
export function netIndex(parts) {
  const nets = new Map()
  for (const [ref, [, , , pins]] of Object.entries(parts))
    for (const [pad, net] of pins)
      if (pad && net) {
        if (!nets.has(net)) nets.set(net, [])
        nets.get(net).push(ref + '.' + pad)
      }
  return nets
}
function connector(parts, ref) {
  return Object.fromEntries(parts?.[ref]?.[3] ?? [])
}
function headers(places, pcbs, changes) {
  const hops = []
  for (const p of places.filter((p) => p.bay)) {
    const from =
      p.height === 1
        ? places[0]
        : places.find((q) => q.bay === p.bay && q.height === p.height - 1)
    for (const side of [0, 1]) {
      const src = 'J' + (100 + (p.height === 1 ? 2 * (p.bay - 1) : 2) + side),
        dst = 'J' + (100 + side)
      const upper = connector(pcbs[from.type]?.parts, src),
        lower = connector(pcbs[p.type]?.parts, dst)
      const pins = Array.from({ length: 14 }, (_, i) => [
        i + 1,
        upper[i + 1] || null,
        lower[i + 1] || null,
      ])
      if (pins.some(([, a, b]) => !a || !b))
        changes.push(
          'Check header evidence for ' +
            from.id +
            '.' +
            src +
            ' → ' +
            p.id +
            '.' +
            dst,
        )
      hops.push({ from: from.id, source: src, to: p.id, target: dst, pins })
    }
  }
  return hops
}
export function hardware(d, check, inventories) {
  const positions = placements(d)
  const profiles = [
    ...new Map([...check.resolved.values()].map((p) => [p.id, p])).values(),
  ]
  const differences = referenceChanges(d, profiles)
  const boardsUsed = {},
    bindings = {},
    processors = [],
    used = new Map()
  for (const p of positions) {
    if (Object.hasOwn(inventories, p.type)) {
      const inventory = (boardsUsed[p.type] = inventories[p.type])
      const entries = Object.values(inventory.parts)
      p.partCount = entries.length
      p.padCount = entries.reduce((n, part) => n + part[3].length, 0)
    } else
      differences.push('Missing PCB data for ' + p.id + ' (' + p.type + ')')
    for (const c of d.components) {
      const onBoard = p.instance
        ? c.id === p.instance
        : p.id === 'Base'
          ? ['main', 'storage', 'bays'].includes(c.id)
          : c.id.startsWith(p.id + '-')
      if (!onBoard || !refs.has(c.profile)) continue
      bindings[c.id] = {
        board: p.id,
        parts: refs
          .get(c.profile)
          .filter((ref) => !!boardsUsed[p.type]?.parts[ref]),
      }
    }
  }
  const routeByLink = new Map(
    check.routes.map((route) => [route.connection, route]),
  )
  function claim(host, pin, c, signal) {
    if (!host || !pin) return
    const key = host + '.' + pin
    if (!used.has(key)) used.set(key, [])
    used.get(key).push({ connection: c.id, signal })
  }
  const paths = d.connections.map((c) => {
    const bus = d.buses.find((b) => b.id === c.bus),
      port = check.resolved.get(c.component)?.ports.find((p) => p.id === c.port)
    for (const [s, pin] of Object.entries(c.pins))
      claim(bus?.controller, pin, c, s)
    for (const [s, pin] of Object.entries(c.peerPins ?? {}))
      claim(c.component, pin, c, s)
    return {
      connection: c.id,
      controller: bus?.controller ?? null,
      protocol: bus?.type ?? null,
      role: c.clock ?? port?.role ?? null,
      address: port?.address?.fixed ?? c.address ?? null,
      via: busPath(d, bus),
      route: routeByLink.get(c.id) ?? null,
    }
  })
  for (const [host, usb] of check.usb)
    for (const signal of usb.signals)
      claim(host, signal.pin, { id: signal.connection }, signal.signal)
  function addCPU(id, host, platform, position, ref) {
    const type = position?.type
    const board = boardsUsed[type],
      parts = board?.parts,
      chip = connector(parts, ref)
    const w = check.resolved.get(host)?.wiring
    const mapping = position ? pads[platform] : null
    const pico = ['pico', 'pico2'].includes(
      d.components.find((c) => c.id === host)?.profile,
    )
    const pins = new Set([
      ...(w?.pins ?? []),
      ...(w?.reserved ?? []),
      ...Object.keys(mapping ?? {}),
    ])
    if (pico) for (let n = 0; n < 30; n++) pins.add('GP' + n)
    for (const key of used.keys())
      if (key.startsWith(host + '.')) pins.add(key.slice(host.length + 1))
    const gpio = [...pins].sort(orderPins).map((pin) => {
      const pad = mapping?.[pin] ?? null
      const candidate =
        type === 'compute'
          ? board?.tables?.['gpio_map.csv']?.find?.(
              (row) =>
                row.Node === String(Number(ref.slice(1)) - 1) &&
                row.QFN60_pad === pad,
            )
          : null
      const net = chip[pad] || candidate?.Net || null
      if (candidate && chip[pad] && chip[pad] !== candidate.Net)
        differences.push(id + ' ' + pin + ' differs from the Compute pin map')
      const users = [...(used.get(host + '.' + pin) ?? [])]
      const reserved = !!w?.reserved?.includes(pin)
      const internal = pico && !w?.pins.includes(pin)
      const clash = users.some((u) =>
        check.wiringIssues.some(
          (i) =>
            (i.connection === u.connection ||
              i.message?.includes(host + '.' + pin + ' ')) &&
            i.message?.includes(pin),
        ),
      )
      const fixed = net?.startsWith('unconnected-') || net === 'NC'
      const state =
        clash || (users.length && (fixed || internal))
          ? 'review'
          : users.length > 1
            ? 'shared'
            : users.length
              ? 'assigned'
              : position && !net
                ? 'unknown'
                : fixed
                  ? 'NC'
                  : reserved
                    ? 'reserved'
                    : net || internal
                      ? 'on board'
                      : w?.pins.includes(pin)
                        ? 'available'
                        : 'unknown'
      return { pin, pad, net, state, reserved, users }
    })
    const memory = []
    for (const [device, [value]] of Object.entries(parts ?? {})) {
      if (type === 'compute' && (ref !== 'U1' || device !== 'U10')) continue
      const bytes = /^W25Q128/.test(value)
        ? 16777216
        : /^W25Q16/.test(value)
          ? 2097152
          : /^APS6404/.test(value)
            ? 8388608
            : 0
      if (bytes)
        memory.push({
          device,
          kind: value.startsWith('APS') ? 'PSRAM' : 'flash',
          nominalBytes: bytes,
        })
    }
    const usb = check.usb.get(id) ?? null
    for (const problem of usbPCB(type, parts, gpio, usb))
      differences.push(id + ' USB · ' + problem)
    processors.push({
      id,
      host,
      board: position?.id ?? null,
      ref: ref ?? null,
      platform,
      resources: families[platform] ?? {},
      memory,
      usb,
      gpio,
    })
    if (mapping && gpio.some((row) => row.state === 'unknown'))
      differences.push(id + ' has missing pad evidence')
    if (gpio.some((row) => row.state === 'review'))
      differences.push(id + ' has GPIOs that need review')
  }
  for (const p of positions) {
    if (!cpuBoards.has(p.type)) continue
    const host = p.instance ?? (p.id === 'Base' ? 'main' : p.id + '-' + p.type)
    if (p.type === 'compute') {
      for (let n = 1; n <= 4; n++)
        addCPU(host + '-U' + n, host, 'RP2350A', p, 'U' + n)
    } else
      addCPU(
        host,
        host,
        p.type === 'wireless' ? 'ESP32-S3' : 'RP2350A',
        p,
        'U1',
      )
  }
  for (const c of d.components) {
    if (processors.some((p) => p.host === c.id)) continue
    if (
      check.resolved.get(c.id)?.type === 'board' ||
      d.buses.some((b) => b.controller === c.id)
    )
      addCPU(
        c.id,
        c.id,
        boardPlatforms.get(c.profile) ?? 'unspecified',
      )
  }
  const joins = headers(positions, boardsUsed, differences)
  const clocks = new Map()
  for (const c of d.connections) {
    const b = d.buses.find((b) => b.id === c.bus)
    if (b?.type !== 'tdm') continue
    const key = [b.controller, c.pins.bclk, c.pins.fs].join('.')
    if (!clocks.has(key))
      clocks.set(key, {
        driver: b.controller,
        bclk: c.pins.bclk ?? null,
        fs: c.pins.fs ?? null,
        links: [],
      })
    clocks.get(key).links.push(c.id)
  }
  // These are reference-board constraints. They never add a routable bus or a driver.
  const services = []
  for (const p of positions) {
    const type = p.type,
      board = p.id
    const put = (kind, details) => services.push({ board, kind, ...details })
    if (['base', 'baseTwo', 'compact'].includes(type)) {
      put('backplane', {
        host: p.instance ?? 'main',
        resetRelease: 'GP8',
        muxReset: type === 'compact' ? 'GP15' : 'GP1',
        irq: 'GP12',
        adcArm: 'GP9',
        exclusiveDiscovery: true,
      })
      if (type === 'compact')
        put('power', {
          stackEnable: 'GP14',
          requires: 'Qualify the source and load before enabling.',
        })
    }
    if (['processing', 'wireless', 'cv', 'trs'].includes(type)) {
      const host = p.instance ?? board + '-' + type
      put('peer', {
        host,
        localI2C: type === 'wireless' ? ['GP8', 'GP9'] : ['GP2', 'GP3'],
        irqDrive: type === 'wireless' ? 'GP21' : 'GP23',
        transmit:
          type === 'wireless'
            ? [{ lane: 0, data: 'GP38', enable: 'GP48' }]
            : type === 'processing'
              ? 'shared bidirectional lanes'
              : [
                  { lane: 2, data: 'GP14', enable: 'GP15' },
                  {
                    lane: 3,
                    data: type === 'cv' ? 'GP20' : 'GP18',
                    enable: type === 'cv' ? 'GP21' : 'GP19',
                  },
                ],
      })
      if (type === 'processing')
        put('codecTaps', {
          tx: 'GP6',
          rx: 'GP7',
          arm: 'GP24',
          driver: 'unassigned',
        })
    }
    if (type === 'compute')
      put(
        'compute',
        computePlan(
          d,
          boardsUsed[type],
          processors.filter((cpu) => cpu.board === board),
          p,
          differences,
        ),
      )
    if (type === 'codec')
      put('audio', {
        codec: 'U1',
        gate: ['U7', 'U6'],
        arm: 'U7.3',
        inputs: ['J2', 'J3'],
        outputs: ['J4', 'J5'],
      })
    if (type === 'led')
      put('display', {
        dataSelector: 'JP111',
        defaultInput: 'TERM0',
        powerSelector: 'JP110',
        buffer: 'U110',
        pixels: 64,
      })
    if (type === 'ui')
      put('panel', {
        expander: 'U110',
        irq: 'U110.1',
        displaySocket: 'J1',
        buttons: 'button_map.csv',
      })
    if (
      boardsUsed[type]?.parts.J6 &&
      ['processing', 'wireless', 'base', 'baseTwo', 'compact'].includes(type)
    ) {
      const reader = d.connections.find(
        (c) =>
          bindings[c.component]?.board === board &&
          bindings[c.component]?.parts.includes('J6'),
      )
      put('storage', {
        socket: 'J6',
        link: reader?.id ?? null,
        fitted: 'unknown',
        media: 'unknown',
      })
    }
  }
  return {
    version: boardsUsed.compute ? 4 : 3,
    profiles,
    positions,
    bindings,
    boards: boardsUsed,
    processors,
    paths,
    services,
    headerColumns: ['contact', 'sourceNet', 'targetNet'],
    headers: joins,
    partColumns: ['value', 'footprint', 'doNotPopulate', 'padNetPairs'],
    clocks: [...clocks.values()],
    reservations: check.fixed,
    review: [...differences, ...check.issues.map(describe)],
    deferred: [
      ...check.deferred,
      'Allocate CPU work, memory, PIO state machines, IRQs and DMA channels.',
      'Schedule TDM slots and output enables independently of the shared clock.',
      'Confirm fitted options, USB roles, storage media, power and actual performance.',
    ],
    evidence:
      'Design data only. Header pairs use matching contact numbers. Component presence, fitting and signal integrity are unverified.',
  }
}
// Detach shared references and omit undefined properties before entering the YAML schema.
export function portableDesign(design, profiles, inventory) {
  const check = inspect(design, profiles)
  const d = structuredClone(reconcileChecks(design, check))
  for (const c of d.components)
    c.revision = check.resolved.get(c.id)?.revision ?? c.revision
  const portable = hardware(d, check, inventory)
  if (portable.positions.some((p) => !portable.boards[p.type]))
    throw Error(
      'Missing PCB inventory. Reload before saving or download the editable YAML draft.',
    )
  d.extensions = {
    ...d.extensions,
    portable: JSON.parse(JSON.stringify(portable)),
  }
  return validate(d)
}
export function unpackDesign(design) {
  const data = design.extensions?.portable
  if (!data) return { design, profiles: [], boards: {} }
  if (![1, 2, 3, 4].includes(data.version) || !Array.isArray(data.profiles))
    throw Error('Unsupported portable hardware data.')
  const profiles = data.profiles.map((p) => validate(p, 'hardware-profile'))
  inspect(design, profiles)
  const copy = { ...design, extensions: { ...design.extensions } }
  delete copy.extensions.portable
  if (!Object.keys(copy.extensions).length) delete copy.extensions
  const saved = {}
  if (data.version >= 2) {
    for (const { type } of placements(copy)) {
      const board = data.boards?.[type]
      if (
        !Object.hasOwn(boards, type) ||
        !board ||
        typeof board.name !== 'string' ||
        !Array.isArray(board.sources) ||
        !board.parts ||
        !Object.keys(board.parts).length
      )
        throw Error('Missing saved board ' + type)
      for (const [ref, row] of Object.entries(board.parts))
        if (
          !Array.isArray(row) ||
          row.length !== 4 ||
          typeof row[0] !== 'string' ||
          typeof row[1] !== 'string' ||
          typeof row[2] !== 'boolean' ||
          !Array.isArray(row[3]) ||
          !row[3].every(
            (pair) =>
              Array.isArray(pair) &&
              pair.length === 2 &&
              pair.every((s) => typeof s === 'string'),
          )
        )
          throw Error('Invalid saved part ' + type + '.' + ref)
      // Older snapshots include the processor pads but omit the parts between them.
      if (type === 'compute' && data.version < 4) {
        const extra = packedBoard(computeWiring)
        saved[type] = {
          ...board,
          name: boards.compute,
          sources: [...new Set([...board.sources, ...extra.sources])],
          parts: { ...extra.parts, ...board.parts },
        }
      } else saved[type] = board
    }
  }
  return { design: copy, profiles, boards: saved }
}
// Standalone consumer. The embedded catalogue and the edited graph must agree with the snapshot.
export function firmwareInput(design) {
  const { design: d, profiles, boards } = unpackDesign(design)
  const data = design.extensions?.portable
  if (![3, 4].includes(data?.version) || (data.version === 3 && boards.compute))
    throw Error(
      'Reopen and save the design in Hardware Designer first. Compute requires portable v4. Other designs use v3.',
    )
  const report = inspect(d, profiles)
  if (
    report.warnings.length ||
    !same(data, portableDesign(d, profiles, boards).extensions.portable)
  )
    throw Error(
      'Stale hardware snapshot. Reopen and save the design in Hardware Designer.',
    )
  const current = reconcileChecks(d, report)
  const checks = observations(current, report)
  return {
    design: current, hardware: data,
    ...(checks.length && {verification: checks}),
    requiresReview: data.review.length > 0 || checks.some(r => r.result === 'failed'),
  }
}
