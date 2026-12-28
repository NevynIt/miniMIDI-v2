import test from 'node:test'
import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import { standardLibrary, readDesign, writeDesign } from '../web/files.mjs'
import {
  read,
  write,
  inspect,
  extractGroup,
  instantiate,
  addGroup,
} from '../web/model/index.mjs'
import {
  portableDesign,
  hardware,
  packedBoard,
  firmwareInput,
  unpackDesign,
} from '../web/model/hardware.mjs'
import { usbPairs, shownMode } from '../web/model/usb.mjs'
import { boards } from '../web/inventory/boards.mjs'
import { loadBoard } from '../web/inventory/index.mjs'
import { assemblyView, resetAssembly } from '../web/assembly.mjs'
import { makeGraph } from '../web/ports/graph.mjs'
import { buildStack } from '../web/stack.mjs'

const library = await standardLibrary()
const pcbs = Object.fromEntries(
  await Promise.all(
    Object.keys(boards).map(async (id) => [
      id,
      packedBoard(await loadBoard(id)),
    ]),
  ),
)
const profile = (id) => library.find((p) => p.id === id)
const make = (base = 'baseTwo', bays = [['processing']]) =>
  buildStack({ base, bays }, library).design
const load = async (file) =>
  read(await readFile('web/designs/' + file + '.yaml', 'utf8'))
const standalone = async (d) =>
  firmwareInput(
    await readDesign(await writeDesign(portableDesign(d, library, pcbs))),
  )
const owner = 'bay1h1-processing'
const usb = (h, id = owner) => h.processors.find((p) => p.id === id).usb
const controllers = (m) => m.paths.map((r) => [r.id, r.controller])
const low = [
  ['J1', 'native'],
  ['J2', 'pio'],
]
const high = [
  ['J1', 'disconnected'],
  ['J2', 'native'],
]
const check = (d) => inspect(d, library)

test('Only Processing A3 switches, each placement keeps independent modes and immutable GPIO reservations', async () => {
  const d = make('base', [
    ['processing', 'processing'],
    ['wireless'],
    ['trs'],
    ['cv'],
  ])
  d.components.find((c) => c.id === owner).usbMode = 'high'
  const { hardware: h, requiresReview } = await standalone(d)
  assert.equal(requiresReview, false)
  const plan = usb(h)
  assert.equal(plan.policy, 'selectable')
  assert.deepEqual(plan.requiredModes, ['high'])
  assert.deepEqual(controllers(shownMode(plan)), high)
  assert.deepEqual(plan.selector.switches, ['U7', 'U10'])
  assert.deepEqual(plan.modes[1].paths[1].via, ['U7', 'U10'])
  assert.deepEqual(plan.signals.map((s) => s.pin).sort(), [
    'GP22',
    'GP25',
    'GP4',
    'GP5',
  ])
  const second = usb(h, 'bay1h2-processing')
  assert.equal(second.policy, 'detect')
  assert.deepEqual(second.requiredModes, ['low', 'high'])
  assert.deepEqual(controllers(shownMode(second)), low)
  assert.equal(usb(h, 'main').policy, 'fixed')
  assert.deepEqual(controllers(shownMode(usb(h, 'main'))), low)
  assert.equal(usb(h, 'bay2h1-wireless').modes[0].paths[0].pins.dp, 'GP20')
  for (const id of ['bay3h1-trs', 'bay4h1-cv'])
    assert.deepEqual(controllers(shownMode(usb(h, id))), [['J7', 'native']])
  assert.deepEqual(
    controllers(
      shownMode(usb((await standalone(make('compact', []))).hardware, 'main')),
    ),
    [['J1', 'native']],
  )
})

test('Both drawings follow the selected mux chain and distinguish unplugged data, with boards folded or expanded', () => {
  const d = make()
  const report = check(d)
  const h = hardware(d, report, pcbs)
  const before = write(portableDesign(d, library, pcbs))
  for (const expanded of [false, true]) {
    resetAssembly()
    assemblyView(d, () => {}).expand(expanded)
    const view = assemblyView(d, () => {})
    for (const mode of ['overview', 'wires'])
      for (const level of ['low', 'high']) {
        const preview = new Map([[owner, level]])
        const graph = (layer) =>
          makeGraph(d, report, view, h, { mode, layer, target: owner, preview })
        const g = graph('usb')
        const data = g.links.filter((e) => e.kind === 'usb')
        const n = mode === 'overview' ? 1 : 2
        assert.equal(data.length, (level === 'low' ? 4 : 3) * n)
        assert.equal(g.links.filter((e) => e.pin === 'GP22').length, 2)
        if (level === 'high') {
          assert.ok(!data.some((e) => e.b.endsWith('.J1') || e.pin === 'GP4'))
          assert.equal(
            data.filter((e) => e.a.endsWith('.U7') && e.b.endsWith('.U10'))
              .length,
            n,
          )
          assert.equal(new Set(data.map((l) => l.net)).size, n)
        } else if (mode === 'wires') {
          assert.ok(
            data.some(
              (e) =>
                e.pin === 'GP4' &&
                e.b.endsWith('.U10') &&
                e.left.includes('D+'),
            ),
          )
          assert.ok(
            data.some(
              (e) =>
                e.pin === 'GP5' &&
                e.b.endsWith('.U10') &&
                e.left.includes('D−'),
            ),
          )
        }
        for (const layer of ['all', 'services', 'signals']) {
          const mixed = graph(layer)
          const sockets = mixed.blocks.filter((b) => b.usb === owner)
          assert.equal(sockets.length, 2)
          assert.equal(
            mixed.links.filter((e) => e.usb === owner).length,
            (level === 'low' ? 2 : 1) * n,
          )
        }
      }
  }
  resetAssembly()
  assert.equal(write(portableDesign(d, library, pcbs)), before)
})

test('Data paths, jumper and switch pins are verified against the actual PCB snapshot', () => {
  const d = make()
  const review = (parts) =>
    hardware(d, check(d), {
      ...pcbs,
      processing: { ...pcbs.processing, parts },
    }).review
  for (const [ref, pad] of [
    ['U7', '1'],
    ['U10', '8'],
    ['U10', '7'],
    ['R20', '2'],
    ['U7', '9'],
    ['J1', 'B6'],
    ['J2', 'A4'],
    ['U1', '34'],
  ]) {
    const parts = structuredClone(pcbs.processing.parts)
    parts[ref][3].find((row) => row[0] === pad)[1] = 'not-the-net'
    assert.ok(
      review(parts).some((msg) => msg.includes(owner + ' USB')),
      ref + '.' + pad,
    )
  }
  const edited = structuredClone(library)
  const p = edited.find((p) => p.id === 'processing')
  p.usb.modes[1].paths[0].controller = 'native'
  const report = inspect(d, edited)
  assert.ok(report.issues.some((i) => i.code === 'usb-resource'))
  assert.ok(
    hardware(d, report, pcbs).review.some((msg) =>
      msg.includes('disagrees with PCB'),
    ),
  )
})

test('Design, portable evidence and expected position stay consistent after an offline file round trip', async () => {
  const d = make()
  const part = d.components.find((c) => c.id === owner)
  for (const setting of ['detect', 'low', 'high']) {
    part.usbMode = setting
    const saved = await readDesign(
      await writeDesign(portableDesign(d, library, pcbs)),
    )
    const { hardware: h, design: original } = firmwareInput(saved)
    assert.equal(h.version, 3)
    assert.equal(usb(h).expected, setting === 'detect' ? undefined : setting)
    assert.equal(
      write(portableDesign(original, h.profiles, h.boards)),
      write(saved),
    )
    const edited = structuredClone(saved)
    edited.components.find((c) => c.id === owner).usbMode =
      setting === 'high' ? 'low' : 'high'
    assert.throws(() => firmwareInput(edited), /Stale/)
    usb(saved.extensions.portable).modes[0].paths[1].pins.dp = 'GP6'
    assert.throws(() => firmwareInput(saved), /Stale/)
  }
  const older = portableDesign(d, library, pcbs)
  older.extensions.portable.version = 2
  assert.ok(unpackDesign(older).boards.processing)
  assert.throws(() => firmwareInput(older), /v3/)
})

test('USB templates share pin checks with ordinary buses and preserve per-port power notes', async () => {
  const d = await load('usb')
  const host = d.components[2]
  host.usb.power = 'Powered hub'
  host.usb.connector = 'USB-A'
  const { hardware: h, requiresReview } = await standalone(d)
  assert.equal(requiresReview, false)
  assert.equal(usb(h, 'main').ports[0].connector, 'Onboard Micro-USB')
  assert.equal(usb(h, 'main').ports[1].power, 'Powered hub')
  assert.equal(usb(h, 'main').ports[1].connector, 'USB-A')
  assert.ok(
    h.processors[0].gpio
      .find((g) => g.pin === 'GP4')
      .users.some((u) => u.connection === 'USB.keyboard'),
  )
  host.usb = { processor: 'main', controller: 'native' }
  assert.ok(check(d).issues.some((i) => i.code === 'usb-resource'))
  host.usb = {
    processor: 'main',
    controller: 'pio',
    pins: { dp: 'GP8', dm: 'GP9' },
  }
  const other = await load('alternative')
  other.components.push(host)
  assert.ok(check(other).issues.some((i) => i.code === 'pin-conflict'))
  assert.ok((await standalone(other)).requiresReview)
  host.usb.pins.dm = 'GP11'
  assert.ok(check(d).issues.some((i) => i.code === 'usb-pair'))
  host.usb.pins = { dp: 'GP22', dm: 'GP23' }
  assert.ok(check(d).issues.some((i) => i.code === 'unavailable'))
  delete host.usb
  assert.ok(check(d).issues.some((i) => i.code === 'usb-unassigned'))
})

test('Every offered Pico pair works for either role, with the other role on the single native PHY', async () => {
  const d = await load('usb')
  for (const id of ['pico', 'pico2']) {
    d.components[0].profile = id
    assert.equal(usbPairs(profile(id)).length, 24)
    for (const pins of usbPairs(profile(id)))
      for (const i of [1, 2]) {
        d.components[i].usb = { processor: 'main', controller: 'pio', pins }
        d.components[3 - i].usb = { processor: 'main', controller: 'native' }
        assert.deepEqual(check(d).issues, [])
      }
  }
  d.components[0].profile = 'compact'
  assert.ok(check(d).issues.some((i) => i.code === 'usb-controller'))
})

test('Malformed USB profiles fail schema checks. A fixed board cannot declare detection', () => {
  for (const edit of [
    (p) => p.modes.pop(),
    (p) => p.modes[1].paths.pop(),
    (p) => delete p.selector,
    (p) => (p.modes[1].paths[0].via = ['U7']),
    (p) => (p.modes[0].paths[0].via = ['U99']),
    (p) => delete p.modes[0].paths[1].pins.dm,
    (p) => (p.ports[0].vbus = 'unknown'),
  ]) {
    const p = structuredClone(profile('processing'))
    edit(p.usb)
    assert.throws(() => write(p), /expected/)
  }
  const d = make()
  d.components[0].usbMode = 'detect'
  assert.ok(check(d).issues.some((i) => i.code === 'usb-mode'))
})

test('Group reuse renames USB owners and leaves external owners unassigned', async () => {
  const d = await load('usb')
  const grouped = addGroup(d, {
    id: 'usbKit',
    name: 'USB kit',
    components: d.components.map((c) => c.id),
    groups: [],
    ports: [],
  })
  const copy = instantiate(d, grouped, 'usbKit', 'second')
  assert.equal(copy.components.at(-1).usb.processor, 'second-main')
  assert.deepEqual(check(copy).issues, [])
  grouped.groups[0].components = ['keyboard']
  assert.equal(extractGroup(grouped, 'usbKit').components[0].usb, undefined)
})
