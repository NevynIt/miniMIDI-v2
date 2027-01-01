import assert from 'node:assert/strict'
import { createRequire } from 'node:module'
import { mkdir, readFile, writeFile } from 'node:fs/promises'
import { builds, boards, makeBench } from '../../configurator/web/hardware-design/bench.mjs'
import { landing, drawing, carrier } from '../../configurator/web/hardware-design/bench-drawing.mjs'
import { inspectHardware } from '../apc-emulator/web/standard/designer/hardware.js'
import { firmwareInput, portableDesign, unpackDesign } from '../../configurator/web/model/hardware.mjs'
import { load } from '../../configurator/web/vendor/js-yaml.mjs'
const out = process.env.BENCH_OUT
const maps = []
const html = []
const carriers = []
const files = []
assert.equal(builds.length, 50)
assert.equal(builds.filter((b) => b.candidate).length, 4)
const chips = {
  zero: 'RP2040',
  yd: 'RP2040',
  weact: 'RP2350B',
  usbC: 'RP2350A',
  pi2040: 'RP2040',
  pi2350: 'RP2350B',
  linux: 'BCM2835',
  linux2: 'RP3A0',
}
const csv = (...cells) => cells.map((t) => '"' + String(t).replaceAll('"', '""') + '"').join(',')
const inventory = [csv('Build', 'Processor', 'Name', 'Parts', 'Trial')]
const wiring = [csv('Build', 'Lead', 'Main board or supply', 'Part', 'Signal type')]
const unique = new Set()
for (const b of builds) {
  const n = b.number
  const { design, file, check } = await makeBench(b)
  const { wires, notes, bom, scope } = design.extensions.bench
  assert.deepEqual(check.hardware.review, [], n)
  const snapshot = await inspectHardware(file)
  const model = unpackDesign(design)
  assert.deepEqual(portableDesign(model.design, model.profiles, model.boards), design)
  assert.equal(snapshot.processors[0].platform, chips[b.board])
  assert.equal(snapshot.processors.length, b.fit.includes('peer') ? 2 : 1)
  assert.equal(snapshot.requiresReview, false)
  const pins = check.hardware.processors[0].gpio.filter((g) => g.users.length)
  const assigned = pins.map((g) => g.pin).sort()
  assert.deepEqual(
    [...new Set(wires.map((w) => w.from).filter((f) => /^(GP|BCM)\d+$/.test(f)))].sort(),
    assigned,
    n,
  )
  if (n > '30') {
    const main = snapshot.processors[0]
    const modes = main.usb.modes[0].paths
    assert.equal(modes.filter((p) => p.controller === 'native').length, 1)
    assert.equal(
      main.usb.ports.some((p) => p.role === 'host'),
      b.fit.includes('host'),
    )
    assert.equal(
      main.usb.ports.some((p) => p.role === 'device'),
      b.fit.includes('pc'),
    )
    if (b.linux) {
      assert.equal(main.usb.ports.length, 1)
      assert(assigned.every((p) => p.startsWith('BCM')))
      for (const pin of [48, 49, 50, 51, 52, 53]) assert(assigned.includes('BCM' + pin))
    }
    if (b.board === 'pi2040') {
      assert(!b.fit.includes('hat'))
      for (const pin of [18, 19, 20, 21]) assert(assigned.includes('GP' + pin))
    }
    if (b.board === 'pi2350')
      for (const pin of [30, 31, 40, 41, 42, 43]) assert(assigned.includes('GP' + pin))
    if (b.fit.includes('hat')) {
      assert(!b.fit.includes('line'))
      assert.equal(design.connections.filter((c) => c.component === 'main-keys').length, 8)
      assert(assigned.includes(b.linux ? 'BCM10' : 'GP11'))
    }
    if (b.fit.includes('host') && b.fit.includes('pc')) {
      const dp = { usbC: 12, pi2040: 6, pi2350: 28 }[b.board]
      assert.deepEqual(modes.find((p) => p.controller === 'pio').pins, {
        dp: 'GP' + dp,
        dm: 'GP' + (dp + 1),
      })
    }
  }
  if (b.board === 'zero') assert(assigned.every((p) => Number(p.slice(2)) < 16))
  for (const g of pins.filter((g) => g.state === 'shared'))
    assert(['GP8', 'GP9', 'GP10', 'GP11', 'GP18', 'GP19'].includes(g.pin))
  const key = JSON.stringify([b.board, wires])
  assert(!unique.has(key), n)
  unique.add(key)
  if (b.fit.includes('peer')) {
    const lanes = design.connections.filter((c) => c.bus === 'tdmBus')
    assert.deepEqual(
      lanes.map((c) => [c.port, c.pins.data]),
      [
        ['receive', 'GP4'],
        ['send', 'GP5'],
      ],
    )
    for (const l of lanes) {
      assert.equal(l.clock, 'follower')
      assert.equal(l.pins.bclk, 'GP8')
      assert.equal(l.pins.fs, 'GP9')
      assert.deepEqual(l.peerPins, l.pins)
    }
    assert.equal(snapshot.processors[1].platform, 'RP2040')
  }
  const plan = landing(b, wires)
  const board = carrier(b, wires)
  if (board) {
    assert.equal(new Set(board.links.map((x) => x[1])).size, wires.length)
    const pins = { E3: 'GND', E4: '3V3', K2: 'GP0', K3: 'GP1', G10: 'GP12', H10: 'GP11', I10: 'GP10' }
    for (const [a, z, signal] of board.links) {
      assert.equal(pins[a], signal)
      assert(!pins[z])
    }
  }
  const svg = drawing(b, wires)
  if (b.fit.includes('line'))
    assert(
      wires.some(
        (w) =>
          w.to.startsWith('DAC DIN') &&
          w.from === (b.linux ? 'BCM21' : b.board === 'weact' ? 'GP22' : n > '30' ? 'GP14' : 'GP12'),
      ),
    )
  if (b.fit.includes('stereo')) assert.equal(wires.filter((w) => w.from === 'GP21').length, 2)
  if (n === '01' || n === '02') maps.push(...wires)
  if (n === '19') assert.deepEqual(wires, maps)
  if (n === '02') {
    const stale = structuredClone(design)
    stale.connections[0].pins.din = 'GP10'
    assert.throws(() => firmwareInput(stale))
  }
  if (!out) continue
  const folder = out + '/' + n
  await mkdir(folder, { recursive: true })
  const project = b.linux ? null : load(await readFile(folder + '/firmware.yaml', 'utf8'))
  const rack = load(await readFile(folder + '/rack.yaml', 'utf8'))
  if (project) {
    assert.deepEqual(project.plan.rack, rack)
    assert.deepEqual(load(project.hardware), design)
  }
  for (const mod of Object.values(b.music).flat())
    assert(rack.nodes.some((node) => node.module === mod))
  await writeFile(folder + '/hardware.yaml', await file.text())
  await writeFile(folder + '/wiring.svg', svg)
  if (board) {
    await writeFile(folder + '/carrier.svg', board.image)
    await writeFile(
      folder + '/carrier.csv',
      [
        csv('Zero pad', 'Header pad', 'Signal', 'Cable to'),
        ...board.links.map((link) => csv(...link)),
      ].join('\n') + '\n',
    )
  }
  if (plan) await writeFile(folder + '/layout.svg', plan.image)
  inventory.push(csv(n, boards[b.board], b.name, bom.join(' + '), b.trial))
  wires.forEach((w, i) => wiring.push(csv(n, i + 1, w.from, w.to, w.kind)))
  const base = 'https://ai.dweomyr.it/minimidi/configurator/hardware-design/'
  const url = base + 'bench.html?build=' + n
  const wizard = base + 'wizard.html?bench=' + n
  if (board)
    carriers.push(`<section class="long socket"><div class="top"><a href="https://ai.dweomyr.it/minimidi">miniMIDI</a> &nbsp; / &nbsp; ZERO CARRIERS <b>Perfboard &nbsp; · &nbsp; ${n}</b></div>
 <h1>${n} &nbsp; ${b.name}</h1>
 <p>${b.trial}</p><div class="parts">${bom.join(' · ')} · 16 × 15 isolated pads · 2 × 9-way sockets · 1 × 5-way socket · ${board.links.length} cable header pins · insulated wire</div>
 <h3>Fit the socket on the component side</h3>
 ${board.image}
 <main><div><h3>Build with power removed</h3>
 <ul><li>Use a loose Zero with three rows of downward pins. Dry fit at E2–E10, K2–K10 and F10–J10. Check the USB plug clears the board edge.</li>
 <li>Put header pins at the second hole in each pad pair. Solder the listed links underneath. An insulated ground jumper may daisy-chain the returns.</li>
 <li>Check continuity for each pair and isolation to adjacent pads before inserting the Zero. Connect the external parts by label with short individual leads.</li></ul></div>
 <div><h3>Connect and check</h3><ul>${notes.map((t) => '<li>' + t + '</li>').join('')}</ul></div></main>
 <footer><a href="${url}">Wiring and breadboard alternative</a> &nbsp; · &nbsp; <a href="${wizard}">Setup wizard</a><b>Check fit before soldering</b></footer></section>`)
  const steps = notes.map((s) => '<li>' + s + '</li>').join('')
  const hint =
    n > '30'
      ? 'Onboard signals and HAT contacts are references. Do not duplicate their wiring. Power off before assembly. Check labels and supply capacity.'
      : 'Arrows show direction at the processor. Repeated labels share one electrical connection. Power and returns are included. Follow GPIO numbers and silk labels.'
  const body = `<section class="${wires.length >= 16 || plan ? 'long' : ''}"><div class="top"><a href="https://ai.dweomyr.it/minimidi">miniMIDI</a> &nbsp; / &nbsp; BREADBOARD BUILDS <b>${b.level} &nbsp; · &nbsp; ${n} / ${builds.length}</b></div>
 <h1>${n} &nbsp; ${b.name}</h1><h2>${boards[b.board]}</h2><p>${b.trial}</p>
 <div class="parts">${bom.join(' &nbsp; · &nbsp; ')}</div>
 <main><div><h3>Wiring by signal</h3>${svg}<p class="hint">${hint}</p></div>
 <div><h3>Assembly and first check</h3><ul>${steps}</ul>
 <p class="hint">${scope}</p></div></main>
 ${plan ? '<h3>Optional patch board</h3><div class="layout">' + plan.image + '<p>' + plan.note + '</p></div>' : ''}
 <footer><a href="${url}">Open wiring checklist</a> &nbsp; · &nbsp; <a href="${wizard}">Open setup wizard</a><b>Design proposal &nbsp; / &nbsp; 1 Jan 2027</b></footer></section>`
  html.push(body)
  files.push(
    `- [${n} · ${b.name}](${n}/wiring.svg) · [Hardware YAML](${n}/hardware.yaml) · [Wizard](${wizard})`,
  )
}
console.log(unique.size, 'different wiring plans verified in both readers')
if (out) {
  const style = `@page{size:A4;margin:0}*{box-sizing:border-box}body{margin:0;font:14px/1.42 system-ui,sans-serif;color:#153547}section{width:210mm;height:296.8mm;position:relative;padding:11mm;break-after:page}section:last-child{break-after:auto}.top,footer{font-size:12px;letter-spacing:.5px;border-bottom:1px solid #b8caca;padding-bottom:12px}b{float:right}a,h2{color:#006d5c}.top a{font-size:17px;font-weight:800;text-decoration:none}h1{font-size:30px;margin:17px 0 0;letter-spacing:-.7px}h2{font-size:17px;margin:0}h3{margin:16px 0 9px;font-size:16px}p{margin:11px 0}.parts,.hint{background:#e5f4ef;border-radius:10px;padding:12px;font-size:13px}.hint{background:#f4f6f7}main{display:grid;grid-template-columns:52% 45%;gap:3%}svg{width:100%;height:auto}ul{padding:0 0 0 17px;margin:0;font-size:13px}li{margin:0 0 9px}.layout{display:grid;grid-template-columns:67% 30%;gap:3%;align-items:center;font-size:13px}footer{position:absolute;bottom:9mm;left:11mm;right:11mm;padding:10px 0 0;border-top:1px solid #b8caca;border-bottom:0}.long ul,.long .hint{font-size:12px;line-height:1.32}.long li{margin-bottom:6px}.long .hint{padding:9px}.long h3{margin:11px 0 6px}.long main{grid-template-columns:49% 48%}.socket svg{width:85%;display:block;margin:auto}`
  const markup =
    '<!doctype html><html lang="en"><meta charset="utf-8"><title>miniMIDI · Breadboard builds</title><style>' +
    style +
    '</style>' +
    html.join('') +
    '</html>'
  await writeFile(out + '/index.html', markup)
  await writeFile(out + '/parts.csv', inventory.join('\n') + '\n')
  await writeFile(out + '/wires.csv', wiring.join('\n') + '\n')
  await writeFile(
    out + '/README.md',
    '# miniMIDI · Breadboard builds\n\nStart with 01 for two buttons or 02 for line output. Combine their connections in 19. Read the matching page of the PDF before wiring. Use a loose processor and leave the installed panel alone. Each folder includes hardware and the local musical rack. RP builds also include an editable Firmware Designer project. Linux 39–46 use a separate rack with a Pico 2 reference budget. The RP2350-PiZero in 47–50 is a possible purchase. These are design proposals. Peripheral drivers, capture and multi-processor execution are outside the browser replay. No flash image is included.\n\n' +
      files.join('\n') +
      '\n',
  )
  const { chromium } = createRequire(import.meta.url)('playwright')
  const browser = await chromium.launch({ args: ['--no-sandbox'] })
  try {
    const p = await browser.newPage()
    for (const [name, content] of [
      ['Breadboard', markup],
      ['New-31-50', markup.replace(html.join(''), html.slice(30).join(''))],
      ['Zero-carriers', markup.replace(html.join(''), carriers.join(''))],
    ]) {
      await p.setContent(content)
      const clipped = await p.evaluate(() =>
        Array.from(document.querySelectorAll('section'))
          .filter(
            (el) =>
              el.querySelector('footer').previousElementSibling.getBoundingClientRect().bottom >=
              el.querySelector('footer').getBoundingClientRect().top,
          )
          .map((el) => [
            el.querySelector('h1').innerText,
            Math.ceil(
              el.querySelector('footer').previousElementSibling.getBoundingClientRect().bottom -
                el.querySelector('footer').getBoundingClientRect().top,
            ),
          ]),
      )
      assert.deepEqual(clipped, [])
      await p.pdf({
        path: out + '/miniMIDI-' + name + '.pdf',
        preferCSSPageSize: true,
        printBackground: true,
      })
    }
  } finally {
    await browser.close()
  }
}
