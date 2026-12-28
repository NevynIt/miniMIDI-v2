import test from 'node:test'
import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import { readDesign, standardLibrary } from '../web/files.mjs'
import { inspect } from '../web/model/index.mjs'
import { assemblyView, resetAssembly } from '../web/assembly.mjs'
import { buildStack } from '../web/stack.mjs'
import { upstream, busPath } from '../web/bus-view.mjs'
import { boards } from '../web/inventory/boards.mjs'
import { loadBoard } from '../web/inventory/index.mjs'
import {
  hardware,
  packedBoard,
  firmwareInput,
  portableDesign,
} from '../web/model/hardware.mjs'
import { makeGraph } from '../web/ports/graph.mjs'

const library = await standardLibrary()
const pcbs = Object.fromEntries(
  await Promise.all(
    Object.keys(boards).map(async (key) => [
      key,
      packedBoard(await loadBoard(key)),
    ]),
  ),
)
function setup(bays = [['compute', 'ui'], ['audio']]) {
  const d = buildStack({ base: 'baseTwo', sd: true, bays }, library).design
  const report = inspect(d, library),
    h = hardware(d, report, pcbs)
  resetAssembly()
  const view = () => assemblyView(d, () => {})
  const graph = (options) => makeGraph(d, report, view(), h, options)
  return { d, h, graph, expand: () => view().expand(true) }
}

test('A codec trace starts at the Base and passes through both switches. One endpoint keeps its whole path.', () => {
  const { d, graph, expand } = setup()
  const target = 'bay2h1Local'
  const path = upstream(
    d,
    d.buses.find((b) => b.id === target),
  )
  assert.equal(path.root.id, 'root')
  assert.deepEqual(
    path.steps.map((s) => [s.link.component, s.channel]),
    [
      ['bays', 1],
      ['bay2h1-mux', 0],
    ],
  )
  for (const mode of ['overview', 'wires']) {
    const unit = mode === 'overview' ? 1 : 2
    const g = graph({ mode, layer: 'bus', target })
    assert.equal(g.links.length, 4 * unit)
    const single = graph({
      mode,
      layer: 'bus',
      target,
      endpoint: 'bay2h1-codec-control',
    })
    assert.equal(single.links.length, 3 * unit)
    assert.deepEqual(
      single.links.filter((_, idx) => idx % unit === 0).map((e) => [e.a, e.b]),
      [
        ['main', 'bays'],
        ['bays', 'bay2h1-mux'],
        ['bay2h1-mux', 'bay2h1-codec'],
      ],
    )
    assert.ok(!single.blocks.some((b) => b.id === 'bay2h1-id'))
    assert.ok(single.links.some((e) => e.right.includes('0x18')))
  }
  expand()
  for (const mode of ['wires', 'overview']) {
    const { links } = graph({ mode })
    assert.ok(links.some((e) => e.a === 'bay2h1-mux' && e.b === 'bay2h1-codec'))
    assert.ok(
      !links.some(
        (e) => e.kind === 'i2c' && e.b === 'bay2h1-codec' && e.a === 'main',
      ),
    )
  }
})

test('Unresolved switches and loops leave an explicit break in the upstream chain', () => {
  const { d, graph } = setup()
  const bus = d.buses.find((b) => b.id === 'bay2h1Local')
  bus.via.connection = 'absent'
  assert.equal(upstream(d, bus).fault, 'Missing bus')
  assert.ok(
    !graph({ layer: 'bus', target: bus.id }).links.some((l) => l.a === 'main'),
  )
  bus.via.connection = 'bay2h1-codec-control'
  assert.equal(upstream(d, bus).fault, 'Loop')
  assert.match(busPath(d, bus), /^bay2h1Local → Loop → /)
})

test('Each Compute exposes the same four chips when folded or expanded, without dropping connections', () => {
  const { d, h, graph, expand } = setup([
    ['compute', 'ui'],
    ['compute', 'audio'],
  ])
  const chips = h.processors.filter((c) => c.host !== c.id).map((c) => c.id)
  assert.equal(chips.length, 8)
  const exported = firmwareInput(portableDesign(d, library, pcbs)).hardware
  assert.deepEqual(
    exported.processors.map((c) => c.id),
    h.processors.map((c) => c.id),
  )
  for (const open of [false, true]) {
    if (open) expand()
    for (const mode of ['wires', 'overview']) {
      const { links, blocks } = graph({ mode })
      const found = blocks.flatMap((b) =>
        open ? (b.cpu ? [b.cpu] : []) : (b.cpuIds ?? []),
      )
      assert.deepEqual(found.sort(), [...chips].sort())
      assert.deepEqual(
        new Set(links.flatMap((e) => e.refs)),
        new Set(d.connections.map((c) => c.id)),
      )
      for (const c of d.components)
        assert.ok(
          blocks.some((b) => b.members?.includes(c.id)),
          c.id,
        )
    }
  }
})

test('Every RP2350A sees the clock pair and all four data lines. Filtering does not reassign any pin.', () => {
  const { graph } = setup()
  const opts = { layer: 'compute', target: 'bay1h1' }
  const { links } = graph(opts)
  assert.equal(links.length, 24)
  for (const net of new Set(links.map((l) => l.net)))
    assert.equal(links.filter((l) => l.net === net).length, 4)
  assert.equal(graph({ ...opts, mode: 'overview' }).links.length, 8)
  for (const ref of ['U1', 'U2', 'U3', 'U4']) {
    const chip = 'bay1h1-compute-' + ref
    const g = graph({ ...opts, chip })
    assert.deepEqual(
      g.links.map((l) => [l.left, l.right]),
      [
        ['GP20 BCLK', 'GP14 BCLK'],
        ['GP21 FS', 'GP15 FS'],
        ['GP24 D0', 'GP2 D0'],
        ['GP25 D1', 'GP3 D1'],
        ['GP26 D2', 'GP4 D2'],
        ['GP27 D3', 'GP5 D3'],
      ],
    )
    assert.ok(g.links.every((l) => l.b === 'cpu:' + chip && !l.missing))
    assert.equal(graph({ layer: 'local', target: chip }).links.length, 30)
  }
})

test('Pico 2 starters have an OLED and a complete SPI or four-bit SDIO path', async () => {
  for (const kind of ['spi', 'sdio']) {
    const src = await readFile(
      new URL('../web/designs/pico-oled-' + kind + '.yaml', import.meta.url),
    )
    const d = await readDesign(new Blob([src]))
    const check = inspect(d, library)
    assert.deepEqual(check.wiringIssues, [])
    assert.equal(check.incomplete, false)
    const c = d.connections.find((c) => c.component === 'storage')
    assert.equal(d.buses.find((b) => b.id === c.bus).type, kind)
    assert.equal(Object.keys(c.pins).length, kind === 'spi' ? 4 : 6)
    assert.equal(
      firmwareInput(portableDesign(d, library, pcbs)).requiresReview,
      false,
    )
  }
})
