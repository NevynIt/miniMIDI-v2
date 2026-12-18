// Run from studio/. Optional argument: Studio stage.html to use the host CSS.
// The document only sees the shell API, with no serial, audio or MIDI access.
const { chromium } = require('playwright')
const assert = require('node:assert/strict')
const fs = require('node:fs')
const path = require('node:path')
const html = fs.readFileSync(path.join(__dirname, 'page.html'), 'utf8')
const style = process.argv[2]
  ? fs.readFileSync(process.argv[2], 'utf8').split('<style>')[1].split('</style>')[0]
  : 'body{background:#f3f2ea;margin:0}.view{width:95%;max-width:1180px;margin:12px auto}'
const state = {
  engine: [1, 1, 1, 0],
  seq: [1, 0, 120, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
  show: [3, 1, 1, 36, 1],
  routes: [33, 34, 2, 1, 2, 4, 2, 1, 2, 1, 10],
  audio: [1, 2, 6, 1, 3, 1, 0],
  strips: Array(7).fill(16484),
  master: 90,
  buses: [1, 110, 2, 0],
  rack: [0, 2, 3],
  duet: [0, 0, 2, 1],
  images: [0, 0, 0, 0],
  peaks: [0, 0, 6000, 3100, 14300, 5010, 0, 12545, 19200],
}
async function check(p) {
  const errors = []
  p.setDefaultTimeout(2800)
  p.on('pageerror', (err) => errors.push(err.message))
  p.on('request', (req) => errors.push(req.url()))
  await p.context().setOffline(true)
  await p.setContent(`<!doctype html><meta charset="utf-8"><style>${style}</style>
 <script>window.sent=[];window.reported=[];window.Ensemble={
 onPage(cb){window.pageChange=cb},onStatus(cb){window.update=cb},status:null,
 async send(c){sent.push(c);if(window.fail)throw Error('rejected')},
 report(s){reported.push(s)}
 }</script><div class="view" id="patchbay">${html}</div>`)
  const sync = (s) => p.evaluate((s) => update(s), s)
  const calls = () => p.evaluate(() => sent.splice(0))
  const item = (name) => p.locator('[data-pb="' + name + '"]')
  const pad = (name, r, b) => item(name).locator('[data-row="' + r + '"][data-bit="' + b + '"]')
  const on = (el) => el.getAttribute('aria-pressed').then((x) => x === 'true')
  const active = () => p.locator('button:enabled,input:enabled,select:enabled').count()
  assert.equal(await active(), 0)
  await sync(state)
  assert.deepEqual(await calls(), [])
  assert.equal(await item('midi').locator('.pb-cell').count(), 71)
  assert.equal(await item('audio').locator('.pb-cell').count(), 25)
  assert.equal(await p.locator('.pb-blocked').count(), 20)
  assert.equal(await pad('midi', 10, 64).count(), 0)
  assert.equal(await pad('midi', 6, 32).count(), 0)
  assert.equal(await pad('midi', 2, 128).count(), 0)
  assert.equal(await pad('audio', 6, 4).count(), 0)
  assert.equal(await pad('audio', 5, 4).count(), 0)
  assert(await on(item('scenes').locator('button').nth(1)))
  assert.equal(await item('bar').textContent(), 'Bar 3 / 8')
  for (const w of [350, 412, 710, 800, 942, 1160]) {
    await p.setViewportSize({ width: w, height: 1024 })
    assert(await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth), 'layout ' + w)
    if ([350, 1160].includes(w)) await p.screenshot({ path: 'build/page' + w + '.png', fullPage: true })
  }
  await pad('audio', 2, 1).click()
  await pad('audio', 2, 8).click()
  await pad('midi', 2, 16).click()
  assert.deepEqual(await calls(), ['lead', 'audio 2 7', 'audio 2 15', 'wire 2 18'])
  assert(!(await on(pad('audio', 2, 1))))
  assert.equal(await p.locator('[data-wait]').count(), 3)
  const manual = {
    ...state,
    show: [3, 0, 1, 49, 1],
    audio: [1, 2, 15, 1, 3, 1, 0],
    routes: [33, 34, 18, 1, 2, 4, 2, 1, 2, 1, 10],
  }
  await sync(manual)
  assert.equal(await p.locator('[data-wait]').count(), 0)
  assert(await on(pad('audio', 2, 1)))
  await pad('midi', 0, 64).click()
  await pad('midi', 10, 32).click()
  await pad('midi', 10, 128).click()
  await pad('midi', 6, 64).click()
  await item('chain').click()
  assert.deepEqual(await calls(), ['wire 0 97', 'wire 10 42', 'wire 10 170', 'wire 6 66', 'audio 5 9'])
  await sync({ ...manual, audio: [1, 2, 15, 1, 3, 9, 0] })
  await item('swap').click()
  assert.deepEqual(await calls(), ['audio 0 2', 'audio 1 1', 'audio 3 2', 'audio 5 10'])
  const field = (name) => p.getByRole('slider', { name, exact: true })
  const effect = (i) => item('effects').locator('select').nth(i)
  assert.equal(await effect(1).locator('option[value="4"]').count(), 0)
  assert(await effect(0).locator('option[value="4"]').isDisabled())
  await sync({ ...manual, images: [0, 0, 0, 888] })
  await effect(0).selectOption('4')
  await field('Effect X level').fill('87')
  await p.waitForTimeout(140)
  await effect(1).selectOption('5')
  assert.deepEqual(await calls(), ['bus 0 4 110', 'bus 0 4 87', 'bus 1 5 0'])
  await field('Synth B level').fill('63')
  await field('Synth B pan').fill('11')
  await p.getByRole('button', { name: 'Mute Synth B' }).click()
  await field('Master level').fill('102')
  await p.waitForTimeout(140)
  const controls = await calls()
  assert(controls.includes('strip 3 63 11 1'))
  assert(controls.includes('master 102'))
  assert.equal(await field('Master strip level').inputValue(), '102')
  await sync({ ...manual, peaks: [0, 0, 0, 0, 0, 0, 0, 32768, 32767], rack: [1, 6, 0] })
  assert.equal(await p.locator('.pb-meter i[data-peak]').count(), 4)
  assert((await item('mtip').textContent()).includes('B is silent'))
  await item('scenes').locator('button').nth(2).click()
  await item('play').click()
  await item('tour').click()
  assert.deepEqual(await calls(), ['ferry 2', 'halt', 'show 3'])
  await sync({ ...state, show: [2, 1, 1, 12, 0] })
  assert(await item('scenes').locator('button').first().isDisabled())
  await item('play').click()
  await item('lead').click()
  await item('harm').click()
  await item('minor').click()
  await item('major').click()
  assert.deepEqual(await calls(), ['start', 'lead', 'harmony 1', 'minor 127', 'minor 0'])
  const note = item('notes').locator('button').nth(4)
  await note.click()
  await p.waitForTimeout(200)
  await note.hover()
  await p.mouse.down()
  await p.evaluate(() => pageChange('synth'))
  await p.mouse.up()
  assert.deepEqual(await calls(), ['key 2 50 94', 'key 2 50 0', 'key 2 50 94', 'key 2 50 0'])
  await p.evaluate(() => (window.fail = true))
  await pad('audio', 0, 2).click()
  assert(!(await on(pad('audio', 0, 2))))
  assert.deepEqual(await p.evaluate(() => reported), ['rejected'])
  await calls()
  await field('Master level').fill('18')
  await sync(null)
  await p.waitForTimeout(130)
  assert.equal(await active(), 0)
  assert.deepEqual(await calls(), [])
  await sync(state)
  assert.equal(await field('Master level').inputValue(), '90')
  assert.deepEqual(await calls(), [])
  assert.deepEqual(errors, [])
  console.log(
    'PASS Studio page · 96 routes · presets · hold · rapid edits · record/arp · X → Y · VM · levels · peaks · keys · reject · reconnect · 350–1160 px',
  )
}
;(async () => {
  fs.mkdirSync('build', { recursive: true })
  const browser = await chromium.launch({ args: ['--disable-audio-output', '--no-sandbox'] })
  try {
    await check(await browser.newPage())
  } finally {
    await browser.close()
  }
})().catch((err) => {
  console.error(err)
  process.exitCode = 1
})
