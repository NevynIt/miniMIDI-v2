// Run from the lab directory. Only a null audio destination is used.
const { chromium } = require('playwright')
const assert = require('node:assert/strict')
const { pathToFileURL } = require('node:url')
const fs = require('node:fs')
const url = process.env.PATCHBAY_URL || 'http://127.0.0.1:8109/'
const errors = []
async function open(b, link, width = 1280) {
  const p = await b.newPage({ viewport: { width, height: 960 } })
  p.setDefaultTimeout(4500)
  p.on('pageerror', (e) => errors.push(String(e)))
  p.on('console', (m) => {
    if (m.type() === 'error') errors.push(m.text())
  })
  await p.addInitScript(() => {
    window.AudioContext = class extends window.AudioContext {
      constructor(options) {
        super({ ...options, sinkId: { type: 'none' } })
        if (this.sinkId?.type !== 'none') throw Error('A silent output is required.')
      }
    }
    // Observe actual samples posted from the worklet. No app testing API.
    window.signals = []
    if (window.AudioWorkletNode)
      window.AudioWorkletNode = class extends AudioWorkletNode {
        constructor(...args) {
          super(...args)
          this.port.addEventListener('message', ({ data }) => {
            if (data.stats) {
              window.telemetry = data.stats
              window.signals.push(Math.max(...data.wave.map(Math.abs)))
              if (window.signals.length > 160) window.signals.shift()
            }
          })
        }
      }
  })
  if (link.startsWith('file:')) await p.context().setOffline(true)
  await p.goto(link)
  await p.waitForFunction(() => document.querySelector('#status').textContent === 'WASM ready')
  return p
}
async function suite(b) {
  const p = await open(b, url)
  const click = (q) => p.click(q)
  const sel = (q, i) => p.selectOption(q, String(i))
  const pad = (a, b) => `.pad[data-a="${a}"][data-b="${b}"]`
  const lit = async (a, b) => (await p.getAttribute(pad(a, b), 'aria-pressed')) === 'true'
  const check = (a, b, on = true) => lit(a, b).then((v) => assert.equal(v, on, `${a} to ${b}`))
  const song = (i) => sel('#scene', i)
  const rows = () =>
    p
      .locator('#journal tbody tr')
      .evaluateAll((rows) => rows.map((r) => Array.from(r.cells, (c) => c.textContent)))
  const waitForN = async (n) =>
    p.waitForFunction((n) => document.querySelectorAll('#journal tbody tr').length >= n, n)
  const playKey = async () => {
    await click('[data-tab="keys"]')
    await p.locator('#note60').focus()
    await p.keyboard.down('a')
    await p.waitForTimeout(140)
    await p.keyboard.up('a')
  }
  await check(0, 8)
  await click('#play')
  await p.waitForFunction(() => window.signals.some((v) => v > 0.015))
  await p.keyboard.down('a')
  await p.waitForTimeout(90)
  await p.screenshot({ path: 'build/desktop.png', fullPage: true })
  await p.keyboard.up('a')
  await sel('#listen', 1)
  await p.evaluate(() => {
    window.signals.length = 0
  })
  await p.waitForFunction(() => window.signals.some((v) => v > 0.005))
  await sel('#listen', 0)
  await click('#play')
  await click('summary')
  await click('#clear')
  await click('#rec')
  await p.waitForFunction(() => window.telemetry?.[7] === 1)
  await playKey()
  await waitForN(2)
  assert.deepEqual(
    (await rows()).map((r) => r[3]),
    ['On C4', 'Off C4'],
  )
  await click('#rec')
  await sel('#filter', 8)
  assert.deepEqual(
    (await rows()).map((r) => r[3]),
    ['On D4', 'On F♯4', 'On A4', 'Off D4', 'Off F♯4', 'Off A4'],
  )
  await click('#clear')
  await click('#replay')
  await waitForN(2)
  assert.deepEqual(
    (await rows()).map((r) => r[3]),
    ['On C4', 'Off C4'],
  )
  await sel('#filter', 11)
  await click('[data-tap="1"]')
  await playKey()
  await waitForN(6)
  assert.equal((await rows()).length, 6)
  console.log('PASS · rendered audio, dry/wet recording, single replay and exact notes')
  await sel('#add', 0)
  await click('[aria-label="Move up Transpose"]')
  assert.equal(await p.locator('.fx b').first().textContent(), 'Transpose')
  await click('[aria-label="Bypass Harmony"]')
  assert.equal(await p.locator('.fx.bypass').count(), 1)
  await click('[aria-label="Remove Transpose"]')
  await click('#audio')
  await sel('#tone', 3)
  await sel('#add', 7)
  await click('[aria-label="Move up Echo"]')
  await check(14, 24)
  await click('#batch')
  await click(pad(14, 24))
  await click(pad(14, 25))
  await click('#batch')
  await check(14, 24)
  await check(14, 25)
  await click('#batch')
  await click(pad(14, 24))
  await click(pad(14, 25))
  await click('#apply')
  await check(14, 24, false)
  await check(14, 25, false)
  await click('#undo')
  await check(14, 24)
  await check(14, 25)
  await click('#midi')
  await click('[data-tab="devices"]')
  await sel('#ext', 1)
  await click(pad(0, 12))
  assert(await p.locator(pad(0, 12) + '.pending').count())
  await sel('#ext', 2)
  assert(await p.locator(pad(0, 12) + '.pending').count())
  await click('#tdm')
  await click(pad(0, 13))
  assert(await p.locator(pad(0, 13) + '.pending').count())
  await sel('#ext', 0)
  await check(0, 12)
  assert.equal(await p.locator(pad(0, 12) + '.pending').count(), 0)
  await click('#tdm')
  await playKey()
  await p.waitForFunction(() => window.telemetry[16 + 33 + 13] > 0)
  console.log('PASS · effects, instrument swap, atomic edit/cancel/undo, pending and remote inbox')
  await song(5)
  assert.equal(await p.textContent(pad(5, 8)), '+1')
  await click('#play')
  await p.waitForFunction(() => window.telemetry[14] === 1)
  await p.keyboard.press('Escape')
  await p.waitForFunction(() => window.telemetry[10] === 1)
  await p.waitForTimeout(180)
  assert.equal(await p.evaluate(() => Math.max(...window.signals.slice(-3))), 0)
  await click('#audio')
  await click(pad(14, 28))
  await click(pad(20, 28))
  await click('#midi')
  assert.equal(await p.textContent(pad(5, 8)), '')
  await p.waitForTimeout(100)
  assert.equal(await p.evaluate(() => window.telemetry[10]), 1)
  await click('#panic')
  await p.waitForFunction(() => window.telemetry[10] === 0)
  await song(4)
  for (const windowSize of [48, 64]) {
    await click('[data-tab="devices"]')
    await sel('#tick', windowSize)
    await click('#clear')
    await click('#probe')
    await waitForN(7)
    const ev = await rows()
    assert.deepEqual(
      ev.map((r) => r[3]),
      ['On C4', 'CC74', 'CC74', 'Off C4', 'On C4', 'CC74', 'Off C4'],
    )
    assert.deepEqual(
      ev.map((r) => +r[0] - ev[0][0]),
      [0, 4, 16, 20, 20, 36, 44],
    )
    assert.deepEqual(
      ev.map((r) => +r[4]),
      [101, 32, 96, 0, 101, 48, 0],
    )
  }
  console.log('PASS · Panic latch, live repair, 48/64-frame common score')
  await song(2)
  await click('#play')
  await p.waitForFunction(() => window.telemetry[14] === 1)
  await click('[data-view="diagram"]')
  await p.dragAndDrop('.wiremap [data-p="19"]', '.wiremap [data-p="30"]')
  await click('[data-view="list"]')
  const room = p.locator('.route').filter({ hasText: 'Room R' })
  assert.equal(await room.count(), 2)
  await room.last().locator('[data-cut]').click()
  await room.first().locator('select').selectOption('30')
  await click('[data-view="pads"]')
  await check(19, 30)
  await click('#slots')
  assert.equal(await p.locator('.port.horiz').count(), 2)
  await click(pad(17, 25))
  await click('#slots')
  await check(16, 24)
  await check(17, 25, false)
  await check(18, 26)
  await check(19, 30)
  await click('[data-tab="steps"]')
  await sel('[aria-label="Step 1"]', -1)
  const audio = p.waitForEvent('download')
  await click('#bounce')
  const wav = fs.readFileSync(await (await audio).path())
  assert.equal(wav.toString('ascii', 0, 4), 'RIFF')
  assert.equal(wav.readUInt32LE(24), 48000)
  assert.equal(wav.readUInt32LE(40), wav.length - 44)
  assert(wav.subarray(44).some((b) => b))
  assert.equal(await p.evaluate(() => window.telemetry[14]), 1)
  console.log('PASS · stereo WAV with live player undisturbed')
  const download = p.waitForEvent('download')
  await click('#save')
  const file = await (await download).path()
  await song(6)
  await p.setInputFiles('#project', file)
  await click('#audio')
  await check(19, 30)
  await p.setInputFiles('#project', {
    name: 'bad.json',
    mimeType: 'application/json',
    buffer: Buffer.from('{}'),
  })
  await p.waitForSelector('#notice.error')
  await check(19, 30)
  await p.reload()
  await click('#audio')
  await check(19, 30)
  await song(3)
  await click('#enable')
  await p.waitForFunction(() => window.signals.some((v) => v > 0.02))
  await sel('#stereo', 0)
  await p.waitForFunction(() => window.telemetry[16 + 25] < 0.001 && window.telemetry[16 + 24] > 0.01)
  await check(32, 25)
  console.log('PASS · kit drag/list/slots, JSON round-trip, bad file, reload, silent R keeps cable')
  await p.close()
  const offline = await open(b, pathToFileURL(process.cwd() + '/dist/Patchbay.html').href, 390)
  await offline.click('#play')
  await offline.waitForFunction(() => window.signals.some((v) => v > 0.01))
  await offline.screenshot({ path: 'build/phone.png', fullPage: true })
  for (const width of [320, 390, 768, 1024, 1440]) {
    await offline.setViewportSize({ width, height: 900 })
    assert(
      await offline.evaluate(() => document.documentElement.scrollWidth <= window.innerWidth),
      'Page overflow at ' + width,
    )
  }
  await offline.close()
  console.log('PASS · worklet from disk and 320–1440 px layout')
  assert.deepEqual(errors, [])
}
;(async () => {
  const b = await chromium.launch({
    args: ['--mute-audio', '--disable-background-networking'],
  })
  try {
    await suite(b)
  } finally {
    await b.close()
  }
})().catch((err) => {
  console.error(err, errors)
  process.exitCode = 1
})
