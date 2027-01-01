import assert from 'node:assert/strict'
import { createRequire } from 'node:module'
import { mkdir, writeFile } from 'node:fs/promises'
import { builds, makeBench } from '../../configurator/web/hardware-design/bench.mjs'
import { drawing, assembly } from '../../configurator/web/hardware-design/bench-drawing.mjs'
import { estimate } from '../../configurator/web/hardware-design/build-cost.mjs'
import { inspectHardware } from '../apc-emulator/web/standard/designer/hardware.js'
import { load } from '../../configurator/web/vendor/js-yaml.mjs'
const { chromium } = createRequire(import.meta.url)('playwright')
const out = process.env.BENCH_OUT
const root = (process.env.DESIGNER_ORIGIN || 'http://127.0.0.1:8115') + '/hardware-design/'
const obsolete = /on hand|considering|under consideration|parts bin|possible purchase|purchase option/i
const save = async (folder, name, data) => {
  if (!out) return
  await mkdir(out + '/' + folder, { recursive: true })
  await writeFile(out + '/' + folder + '/' + name, data)
}
const plans = []
const csv = ['Build,Parts subtotal USD,Reference,Line USD,Source']
for (const b of builds) {
  const quote = estimate(b)
  for (const l of quote.lines) {
    assert(l.url.startsWith('https://') && Number.isInteger(l.cents) && l.cents > 0)
    csv.push(
      [b.number, (quote.total / 100).toFixed(2), l.name, (l.cents / 100).toFixed(2), l.url]
        .map((v) => '"' + v + '"')
        .join(','),
    )
  }
  for (const sides of b.board === 'zero' ? [false, true] : [false]) {
    const dir = b.number + (sides ? '/sides' : '')
    const { file, design, check } = await makeBench(b, sides)
    const yaml = await file.text()
    assert.doesNotMatch(yaml, obsolete)
    const { wires } = design.extensions.bench
    if (sides) {
      assert.deepEqual(check.hardware.review, [])
      const snap = await inspectHardware(file)
      assert.equal(snap.processors[0].platform, 'RP2040')
      assert.equal(snap.requiresReview, false)
      const pins = check.hardware.processors[0].gpio
      assert(!pins.some((g) => /^GP(9|1[0-3])$/.test(g.pin)))
      const remap = { GP9: 'GP14', GP10: 'GP26', GP11: 'GP27', GP12: 'GP28', GP13: 'GP29' }
      const original = (await makeBench(b)).design.extensions.bench.wires
      assert.deepEqual(
        wires,
        original.map((w) => ({ ...w, from: remap[w.from] || w.from })),
      )
      assert.deepEqual(
        [...new Set(wires.map((w) => w.from).filter((f) => f.startsWith('GP')))].sort(),
        pins
          .filter((p) => p.users.length)
          .map((p) => p.pin)
          .sort(),
      )
      await save(dir, 'hardware.yaml', yaml)
      await save(dir, 'wiring.svg', drawing(b, wires))
    }
    for (const base of ['breadboard', 'perfboard']) {
      const { image, rows, direct, fixed } = assembly(b, wires, base, sides)
      const all = [...rows.map((r) => r.lead), ...direct, ...fixed]
      for (const w of wires) assert.equal(all.filter((x) => x === w).length, 1)
      const pads = rows.flatMap((r) => [r.output, ...(r.first && r.input ? [r.input] : [])])
      assert.equal(pads.length, new Set(pads).size)
      assert(rows.every((r) => !/host D|onboard|HAT |Speaker /.test(r.lead.to)))
      if (sides && b.number === '26' && base === 'breadboard') assert(!image.includes('C2–C10'))
      plans.push({ dir, base, image })
      await save(dir, base + '.svg', image)
    }
  }
}
assert.equal(plans.length, 132)
await save('.', 'prices.csv', csv.join('\n') + '\n')
const browser = await chromium.launch({ args: ['--no-sandbox'] })
try {
  let page = await browser.newPage()
  page.setDefaultTimeout(7500)
  const errors = []
  page.on('pageerror', (e) => errors.push(String(e)))
  const download = async (selector) => {
    const [file] = await Promise.all([page.waitForEvent('download'), page.click(selector)])
    return (await file.createReadStream()).toArray().then((a) => Buffer.concat(a).toString())
  }
  await page.setContent(plans.map((p) => p.image).join(''))
  const overflow = await page.locator('svg').evaluateAll((svgs) =>
    svgs.flatMap((svg, i) =>
      [...svg.querySelectorAll('text')].flatMap((t) => {
        const r = t.getBBox()
        return r.x < 0 || r.x + r.width > 600 || r.y + r.height > svg.height.baseVal.value
          ? [i, t.textContent]
          : []
      }),
    ),
  )
  assert.deepEqual(overflow.slice(0, 8), [])
  await page.goto(root + 'shop.html')
  const count = async (n) => assert.equal(await page.locator('#grid .product').count(), n)
  const check = async (k) => page.check('#facets input[value="' + k + '"]')
  await page.waitForSelector('.product')
  await count(50)
  assert.doesNotMatch(await page.innerText('body'), obsolete)
  // Match each image to its build even after reordering or narrowing the results.
  const mode = async (label) => page.locator('.switches').getByText(label, { exact: true }).click()
  const order = async () => page.locator('#grid .photo b').allTextContents()
  const scenes = async () =>
    page
      .locator('#grid .scene')
      .evaluateAll((nodes) =>
        nodes.map((el) => el.style.backgroundImage + ' ' + el.style.backgroundPosition),
      )
  await mode('Music')
  const images = await scenes()
  assert.equal(new Set(images).size, builds.length)
  assert.equal(
    await page.evaluate(async () => {
      const urls = new Set(
        [...document.querySelectorAll('.scene')].map((e) => e.style.backgroundImage.slice(5, -2)),
      )
      await Promise.all(
        [...urls].map(async (src) => {
          const img = new Image()
          img.src = src
          await img.decode()
        }),
      )
      return urls.size
    }),
    6,
  )
  await mode('Gallery')
  assert.deepEqual(await scenes(), images)
  await page.reload()
  await page.waitForSelector('#grid .tile .scene')
  assert.equal(await page.locator('.tile').count(), 50)
  for (const width of [320, 390, 768, 1280]) {
    await page.setViewportSize({ width, height: 820 })
    assert(
      await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth),
      'gallery overflow ' + width,
    )
  }
  for (const key of [
    'name',
    'reverse',
    'cheap',
    'dear',
    'board',
    'goal',
    'sound',
    'rich',
    'few',
    'number',
  ]) {
    await page.selectOption('#sort', key)
    const numbers = await order()
    assert.deepEqual(
      await scenes(),
      numbers.map((n) => images[Number(n) - 1]),
    )
    const sorted = numbers.map((n) => builds[Number(n) - 1])
    if (['cheap', 'dear'].includes(key)) {
      const prices = sorted.map((b) => estimate(b).total)
      assert.deepEqual(
        prices,
        [...prices].sort((a, b) => (key === 'cheap' ? a - b : b - a)),
      )
    }
    if (['goal', 'board', 'sound', 'rich', 'few'].includes(key))
      assert.equal(await page.locator('.group-name').count(), 50)
  }
  await check('sides')
  await check('line')
  await page.selectOption('#sort', 'cheap')
  await page.selectOption('#base', 'perfboard')
  const filtered = await order()
  assert.equal(filtered.length, 5)
  await page.locator('.tile').first().click()
  await page.waitForSelector('#viewer[open]')
  assert.match(await page.getAttribute('#viewer .photo', 'href'), /build=02&base=perfboard&pins=sides/)
  assert.match(await page.getAttribute('#viewer .buttons a:last-child', 'href'), /pins=sides&bench=02/)
  await page.waitForSelector('#viewer .photo .scene')
  await page.click('#viewer .alternate')
  await page.waitForSelector('#viewer .photo svg')
  await page.waitForSelector('#viewer .alternate .scene')
  await page.keyboard.press('ArrowLeft')
  assert.equal(await page.innerText('#viewer .photo b'), filtered.at(-1))
  await page.click('#next')
  assert.equal(await page.innerText('#viewer .photo b'), filtered[0])
  await page.keyboard.press('Escape')
  await mode('Hardware')
  assert.equal(await page.locator('#grid .tile svg').count(), 5)
  await page.goto(root + 'shop.html')
  await page.waitForSelector('#grid .tile svg')
  await mode('Cards')
  await count(50)
  await check('linux')
  await check('linux2')
  await count(8)
  await check('hat')
  await count(2)
  await page.click('#chips button:last-child')
  await check('sides')
  await count(16)
  await check('line')
  await count(5)
  await page.fill('#high', '11')
  await count(1)
  await page.selectOption('#base', 'perfboard')
  await page.reload()
  await page.waitForSelector('.product')
  await count(1)
  assert.match(await page.getAttribute('.photo', 'href'), /build=02&base=perfboard&pins=sides/)
  await page.selectOption('#cost', 'board')
  await count(5)
  await page.fill('#search', 'buttons piano')
  await count(1)
  await page.click('#chips button:last-child')
  await page.selectOption('#cost', 'total')
  await page.selectOption('#sort', 'cheap')
  const cents = await page.locator('.price strong').allTextContents()
  const sorted = cents.map((t) => Number(t.slice(1)))
  assert.deepEqual(
    sorted,
    [...sorted].sort((a, b) => a - b),
  )
  for (const width of [320, 390, 768, 1280]) {
    await page.setViewportSize({ width, height: 820 })
    assert(
      await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth),
      'overflow ' + width,
    )
  }
  await check('sides')
  await check('line')
  await page.locator('.photo[href*="build=02"]').click()
  await page.waitForSelector('#review')
  assert(await page.isChecked('#sides'))
  assert.match(await download('button:has-text("Mounting SVG")'), /K2–K10/)
  await page.click('#detail button:has-text("Breadboard")')
  assert.match(await download('button:has-text("Mounting SVG")'), /C2–C10/)
  const [hd] = await Promise.all([page.waitForEvent('popup'), page.click('#review')])
  await hd.waitForSelector('#pin-audit:visible')
  assert.match(await hd.innerText('#pin-audit'), /GP28/)
  await hd.close()
  await page.click('#detail a:has-text("Use in wizard")')
  await page.waitForSelector('#edit:enabled')
  assert.match(await download('#hardwareYaml'), /bench_zero_sides/)
  for (const b of builds.filter((b) => b.board === 'zero')) {
    await page.close()
    page = await browser.newPage()
    page.on('pageerror', (e) => errors.push(String(e)))
    page.setDefaultTimeout(7500)
    console.log(b.number, 'side headers')
    await page.goto(root + 'wizard.html?bench=' + b.number + '&pins=sides')
    await page.waitForSelector('#edit:enabled')
    const yaml = await download('#hardwareYaml')
    assert.equal(yaml, await (await makeBench(b, true)).file.text())
    assert.doesNotMatch(await page.innerText('body'), obsolete)
    await page.click('#next')
    await page.click('#next')
    await page.waitForSelector('#project:enabled')
    const project = await download('#project')
    assert.deepEqual(load(load(project).hardware), load(yaml))
    await save(b.number + '/sides', 'firmware.yaml', project)
    await save(b.number + '/sides', 'rack.yaml', await download('#rack'))
  }
  assert.deepEqual(errors, [])
  console.log(
    '50 catalogue entries, 132 mounting diagrams, 16 side-header exports and browser handoff passed',
  )
} finally {
  await browser.close()
}
