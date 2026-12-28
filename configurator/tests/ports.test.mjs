import test from 'node:test'
import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import { inspect, read, write } from '../web/model/index.mjs'
import { standardLibrary, readDesign, writeDesign } from '../web/files.mjs'
import { assemblyView, resetAssembly } from '../web/assembly.mjs'
import { makeGraph } from '../web/ports/graph.mjs'
import { buildStack, expansionNames } from '../web/stack.mjs'
import { boards } from '../web/inventory/boards.mjs'
import { loadBoard } from '../web/inventory/index.mjs'
import {
  hardware,
  packedBoard,
  portableDesign,
  unpackDesign,
  firmwareInput,
} from '../web/model/hardware.mjs'

const library = await standardLibrary()
const pcbs = Object.fromEntries(
  await Promise.all(
    Object.keys(boards).map(async (key) => [
      key,
      packedBoard(await loadBoard(key)),
    ]),
  ),
)
const twin = () =>
  buildStack(
    {
      base: 'baseTwo',
      bays: [
        ['processing', 'ui'],
        ['audio', 'led'],
      ],
    },
    library,
  ).design
function assertGraph(d) {
  const check = inspect(d, library)
  const h = hardware(d, check, pcbs)
  assert.deepEqual(h.review, [])
  const links = d.connections.map((c) => c.id)
  resetAssembly()
  for (const expanded of [false, true]) {
    assemblyView(d, () => {}).expand(expanded)
    const view = assemblyView(d, () => {})
    for (const mode of ['overview', 'wires']) {
      const graph = makeGraph(d, check, view, h, { mode })
      assert.deepEqual(
        new Set(graph.links.flatMap((e) => e.refs)),
        new Set(links),
        mode + ' collapsed=' + !expanded,
      )
      const ids = new Set(graph.blocks.map((b) => b.id))
      for (const row of graph.links) {
        assert.ok(ids.has(row.a) && ids.has(row.b) && row.a !== row.b)
        if (mode === 'wires' && row.s)
          for (const id of row.refs)
            assert.equal(
              d.connections.find((c) => c.id === id).pins[row.s],
              row.pin,
            )
      }
      for (const c of d.components)
        assert.ok(
          graph.blocks.some((n) => n.members?.includes(c.id)),
          c.id,
        )
      if (mode === 'wires')
        for (const c of d.connections)
          for (const s of Object.keys(c.pins))
            assert.ok(
              graph.links.some((e) => e.refs.includes(c.id) && e.s === s),
              c.id + ' ' + s,
            )
    }
  }
  resetAssembly()
  return h
}
test('Both drawings cover every endpoint with groups open and closed, across all stacks and references', async () => {
  for (const base of ['base', 'baseTwo', 'compact'])
    for (const type of Object.keys(expansionNames))
      assertGraph(buildStack({ base, bays: [[type]] }, library).design)
  for (const { file } of JSON.parse(
    await readFile('web/designs/index.json', 'utf8'),
  ))
    assertGraph(read(await readFile('web/designs/' + file, 'utf8')))
  const d = twin()
  const h = assertGraph(d)
  const graph = makeGraph(
    d,
    inspect(d, library),
    assemblyView(d, () => {}),
    h,
    { mode: 'wires' },
  )
  assert.equal(graph.links.filter((e) => e.s === 'bclk').length, 2)
  assert.equal(
    graph.links
      .filter((e) => e.host === 'main' && e.pin === 'GP20')
      .flatMap((e) => e.refs).length,
    5,
  )
  assert.equal(
    graph.links.find((e) => e.c?.component === 'bay2h1-codec' && e.s === 'din')
      .right,
    'P4 DIN',
  )
})
test('Twin stack is independently readable without a library, editor or layout', async () => {
  const d = twin()
  d.extensions = {
    portLayout: { version: 1, maps: { overview: { main: [80, 30] } } },
    annotation: 'on the desk',
  }
  const out = portableDesign(d, library, pcbs)
  const yaml = await writeDesign(out)
  const doc = await readDesign(yaml)
  delete doc.extensions.portLayout
  const { hardware: h, requiresReview, design: original } = firmwareInput(doc)
  assert.equal(requiresReview, false)
  assert.equal(original.extensions.annotation, 'on the desk')
  assert.deepEqual(original.connections, d.connections)
  assert.equal(h.positions.length, 5)
  assert.equal(h.headers.length, 8)
  assert.equal(h.headers.flatMap((e) => e.pins).length, 112)
  assert.equal(h.clocks.length, 1)
  assert.equal(h.clocks[0].links.length, 5)
  assert.equal(
    h.paths.find((p) => p.connection === 'bay2h1-codec-control').address,
    24,
  )
  assert.match(
    h.paths.find((p) => p.connection === 'bay2h1-codec-control').via,
    /bays channel 1.*bay2h1-mux channel 0/,
  )
  assert.equal(h.headers.find((e) => e.to === 'bay2h2').from, 'bay2h1')
  const parts = h.positions.flatMap((b) =>
    Object.values(h.boards[b.type].parts),
  )
  assert.equal(parts.length, 536)
  assert.equal(parts.flatMap((p) => p[3]).length, 2006)
  assert.equal(h.processors.flatMap((p) => p.gpio).length, 60)
  assert.deepEqual(
    h.processors.map((p) =>
      p.memory.map((m) => m.nominalBytes).sort((a, b) => a - b),
    ),
    Array(2).fill([8388608, 16777216]),
  )
  for (const proc of h.processors) {
    assert.equal(proc.gpio.length, 30)
    assert.equal(new Set(proc.gpio.map((r) => r.pad)).size, 30)
    const site = h.positions.find((b) => b.id === proc.board)
    const chip = Object.fromEntries(h.boards[site.type].parts[proc.ref][3])
    for (const row of proc.gpio) assert.equal(row.net, chip[row.pad])
    const gp = (n) => proc.gpio.find((g) => g.pin === 'GP' + n)
    assert.equal(gp(16).net, 'SD_MISO')
    assert.equal(
      h.paths.find((p) => p.connection === gp(16).users[0].connection)
        .controller,
      proc.host,
    )
  }
  assert.equal(
    h.services.filter((s) => s.kind === 'storage' && s.link).length,
    2,
  )
  assert.equal(
    write(portableDesign(original, h.profiles, h.boards)),
    write(doc),
  )
})
test('All placements including spacers, the four Compute CPUs and wireless pins survive a large file', async () => {
  const d = buildStack(
    {
      base: 'base',
      bays: [
        ['compute', 'processing', 'audio', 'led'],
        ['audio', 'audio', 'audio', 'ui'],
        ['trs', 'cv', 'wireless', 'led'],
        ['spacer', 'spacer', 'processing', 'led'],
      ],
    },
    library,
  ).design
  assertGraph(d)
  const blob = await writeDesign(portableDesign(d, library, pcbs))
  assert.ok(blob.size > 262144)
  const { hardware: h } = firmwareInput(await readDesign(blob))
  assert.equal(h.headers.length, 32)
  assert.equal(h.positions.length, 17)
  assert.equal(h.processors.length, 10)
  const pins = h.processors.flatMap((p) => p.gpio)
  assert.equal(pins.length, 306)
  assert.equal(pins.filter((r) => r.state === 'unknown').length, 0)
  assert.equal(
    h.processors
      .find((p) => p.platform === 'ESP32-S3')
      .gpio.find((r) => r.pin === 'GP16').net,
    'TDM_D0_IN',
  )
  const view = assemblyView(d, () => {})
  const check = inspect(d, library)
  for (const p of h.processors)
    assert.equal(
      makeGraph(d, check, view, h, { layer: 'local', target: p.id }).links
        .length,
      p.gpio.length,
    )
  for (const b of h.positions.slice(1))
    assert.equal(
      makeGraph(d, check, view, h, { layer: 'headers', target: b.id }).links
        .length,
      28,
    )
})
test('Alternate boards and unresolved drafts preserve editable choices. Stale snapshots fail closed.', async () => {
  const d = read(await readFile('web/examples/design.yaml', 'utf8'))
  const portable = portableDesign(d, library, pcbs)
  const h = firmwareInput(portable).hardware
  assert.equal(h.processors[0].gpio.length, 30)
  assert.equal(
    h.processors[0].gpio.find((row) => row.pin === 'GP23').state,
    'on board',
  )
  assert.equal(
    h.processors[0].gpio.find((row) => row.pin === 'GP26').state,
    'available',
  )
  const partial = firmwareInput(
    portableDesign(
      d,
      library.filter((p) => p.id !== 'oled'),
      pcbs,
    ),
  )
  assert.ok(partial.requiresReview)
  const edited = portableDesign(twin(), library, pcbs)
  edited.connections.find((c) => c.port === 'card').pins.cs = 'GP19'
  assert.throws(() => firmwareInput(edited), /Stale/)
  const unpacked = unpackDesign(edited)
  const changed = firmwareInput(
    portableDesign(unpacked.design, unpacked.profiles, unpacked.boards),
  )
  assert.ok(changed.requiresReview)
  assert.ok(changed.hardware.review.some((s) => s.includes('storage-card')))
  assert.equal(
    changed.design.connections.find((c) => c.port === 'card').pins.cs,
    'GP19',
  )
  assert.equal(
    changed.hardware.processors[0].gpio.find((r) => r.pin === 'GP19').state,
    'review',
  )
  assert.throws(() => portableDesign(twin(), library, {}), /Missing PCB/)
  const removed = portableDesign(twin(), library, pcbs)
  delete removed.extensions.portable.boards.ui.parts.U110
  assert.throws(() => firmwareInput(removed), /Stale/)
  const bad = portableDesign(twin(), library, pcbs)
  bad.extensions.portable.boards.ui.parts.J1[3] = 'invalid'
  assert.throws(() => firmwareInput(bad), /Invalid saved part/)
})
