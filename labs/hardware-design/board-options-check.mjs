import assert from 'node:assert/strict'
import { createRequire } from 'node:module'
import { mkdir, writeFile } from 'node:fs/promises'
import { builds, boards, makeBench } from '../../configurator/web/hardware-design/bench.mjs'
import {
  boardOptions,
  selectBoard,
  readSelection,
  buildFolder,
  boardSuffix,
} from '../../configurator/web/hardware-design/board-options.mjs'
import {
  assembly,
  drawing,
  carrier,
  landing,
} from '../../configurator/web/hardware-design/bench-drawing.mjs'
import { estimate } from '../../configurator/web/hardware-design/build-cost.mjs'
import { inspectHardware } from '../apc-emulator/web/standard/designer/hardware.js'
import { load } from '../../configurator/web/vendor/js-yaml.mjs'
const { chromium } = createRequire(import.meta.url)('playwright')
const out = process.env.BENCH_OUT
const root = (process.env.DESIGNER_ORIGIN || 'http://127.0.0.1:8115') + '/hardware-design/'
const families = {
  zero: 'RP2040',
  yd: 'RP2040',
  pico: 'RP2040',
  pico2: 'RP2350A',
  z2350: 'RP2350A',
  usbC: 'RP2350A',
  weact: 'RP2350B',
  pi2040: 'RP2040',
  pi2350: 'RP2350B',
  linux: 'BCM2835',
  linux2: 'RP3A0',
}
const jobs = []
let fixed = 0,
  total = 0
for (const ref of builds) {
  const choices = boardOptions(ref)
  assert(choices.includes(ref.board))
  if (choices.length === 1) fixed++
  if (ref.fit.includes('peer')) assert.deepEqual(choices, ['weact'])
  if (ref.number === '07') assert(choices.includes('yd') && choices.includes('pico'))
  for (const board of choices) {
    total++
    const b = selectBoard(ref, board)
    for (const sides of board === 'zero' ? [false, true] : [false]) {
      const suffix = boardSuffix(b, sides)
      const { build, invalid } = readSelection(ref.number, new URLSearchParams(suffix.slice(1)))
      assert(!invalid)
      assert.deepEqual(build, b)
      assert.deepEqual(b.music, ref.music)
      const { file, design, check } = await makeBench(b, sides)
      const plan = design.extensions.bench
      const dir = buildFolder(b, sides)
      const snap = await inspectHardware(file)
      assert.deepEqual(check.hardware.review, [], dir)
      assert.equal(snap.requiresReview, false, dir)
      const main = snap.processors[0]
      assert.equal(main.platform, families[board], dir)
      for (const [role, feature] of [
        ['host', 'host'],
        ['device', 'pc'],
      ])
        assert.equal(
          main.usb.ports.some((p) => p.role === role),
          ref.features.includes(feature),
          dir,
        )
      const pins = check.hardware.processors[0].gpio
        .filter((g) => g.users.length)
        .map((g) => g.pin)
        .sort()
      assert.deepEqual(
        [...new Set(plan.wires.map((w) => w.from).filter((f) => /^(GP|BCM)\d+$/.test(f)))].sort(),
        pins,
        dir,
      )
      if (sides) assert(!pins.some((k) => /^GP(9|1[0-3])$/.test(k)))
      if (board !== 'zero') assert(!carrier(b, plan.wires) && !landing(b, plan.wires))
      assert.equal(plan.bom[0], boards[board])
      const quote = estimate(b)
      assert(Number.isInteger(quote.total) && quote.total > 0)
      if (!b.reference) continue
      const files = { 'hardware.yaml': await file.text(), 'wiring.svg': drawing(b, plan.wires) }
      for (const base of ['breadboard', 'perfboard'])
        files[base + '.svg'] = assembly(b, plan.wires, base, sides).image
      jobs.push({ b, suffix, dir, files, quote })
    }
  }
}
console.log(
  total,
  'board choices,',
  fixed,
  'fixed builds,',
  jobs.length,
  'alternate exports including side headers',
)
assert(readSelection('30', new URLSearchParams('board=pico')).invalid)
assert(readSelection('07', new URLSearchParams('board=yd&pins=sides')).invalid)
assert(readSelection('49', new URLSearchParams('board=pi2040')).invalid)
const browser = await chromium.launch({ args: ['--no-sandbox'] })
try {
  const todo = [...jobs]
  async function worker() {
    const c = await browser.newContext()
    c.setDefaultTimeout(15000)
    while (todo.length) {
      const { b, suffix, dir, files } = todo.shift()
      const p = await c.newPage()
      async function download(id) {
        const [f] = await Promise.all([p.waitForEvent('download'), p.click(id)])
        return Buffer.concat(await (await f.createReadStream()).toArray()).toString()
      }
      try {
        await p.goto(root + 'wizard.html?bench=' + b.number + suffix)
        await p.waitForSelector('#edit:enabled')
        assert((await p.innerText('#shopping')).includes(boards[b.board]))
        assert.equal(await download('#hardwareYaml'), files['hardware.yaml'], dir)
        await p.click('#next')
        await p.click('#next')
        await p.waitForSelector('#rack:enabled')
        assert.equal(await p.isDisabled('#project'), b.linux, dir)
        assert(await p.isDisabled('#compileRack'))
        assert(await p.isEnabled('#listen'), dir)
        files['rack.yaml'] = await download('#rack')
        if (!b.linux) {
          files['firmware.yaml'] = await download('#project')
          const project = load(files['firmware.yaml'])
          assert.deepEqual(load(project.hardware), load(files['hardware.yaml']))
          assert.deepEqual(project.plan.rack, load(files['rack.yaml']))
        }
        if (out) {
          await mkdir(out + '/' + dir, { recursive: true })
          for (const [name, content] of Object.entries(files))
            await writeFile(out + '/' + dir + name, content)
        }
        console.log(dir)
      } catch (error) {
        console.error(dir, (await p.innerText('body')).slice(-500))
        throw error
      } finally {
        await p.close()
      }
    }
    await c.close()
  }
  await Promise.all([worker(), worker(), worker()])
  if (out) {
    const prices = ['Build,Board,Folder,Item,USD,Source']
    for (const { b, dir, quote } of jobs)
      for (const l of quote.lines)
        prices.push(
          [b.number, boards[b.board], dir, l.name, (l.cents / 100).toFixed(2), l.url]
            .map((v) => '"' + v + '"')
            .join(','),
        )
    await writeFile(out + '/board-prices.csv', prices.join('\n') + '\n')
  }
} finally {
  await browser.close()
}
