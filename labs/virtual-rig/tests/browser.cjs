// Run from labs/virtual-rig with the static server on 8106. All sound stays in Chromium.
const { chromium } = require('playwright')
const assert = require('node:assert/strict')
const http = require('node:http')
const fs = require('node:fs')
const { once } = require('node:events')
const base = 'http://127.0.0.1:8106/three/'
const prefix = '/minimidi/virtual-rig/'
const errors = []
const results = {}
const capture = require('./replay.cjs')
fs.mkdirSync('build', { recursive: true })

// Mirror the host's prefix stripping and provide an unmistakable index destination.
const proxy = http.createServer(async (req, res) => {
  if (req.url === '/minimidi') return res.end('Labs index fixture')
  if (!req.url.startsWith(prefix)) return res.writeHead(404).end()
  const upstream = await fetch(base + req.url.slice(prefix.length))
  res.writeHead(upstream.status, { 'Content-Type': upstream.headers.get('content-type') })
  res.end(Buffer.from(await upstream.arrayBuffer()))
})

function observe() {
  // Observe actual page receipts and actual PCM without a speaker or a test mode in the app.
  window.receipts = []
  window.log = []
  window.SharedWorker = class extends SharedWorker {
    constructor(...args) {
      super(...args)
      this.port.addEventListener('message', ({ data }) => {
        if (data.type === 'midi') receipts.push(data)
        if (data.type === 'trace') log.push(data.entry)
      })
    }
  }
  window.AudioContext = class extends AudioContext {
    constructor() {
      super({ sampleRate: 48000, sinkId: { type: 'none' } })
      window.audioContext = this
    }
    createAnalyser() {
      const analyser = super.createAnalyser()
      window.masterTap = analyser
      window.peak = () => {
        const data = new Float32Array(analyser.fftSize)
        analyser.getFloatTimeDomainData(data)
        return Math.max(...data.map(Math.abs))
      }
      return analyser
    }
  }
}

async function setup(browser, options = {}) {
  const c = await browser.newContext({ viewport: { width: 1280, height: 900 }, ...options })
  await c.addInitScript(observe)
  c.setDefaultTimeout(4500)
  c.on('page', p => {
    p.on('pageerror', err => errors.push(String(err)))
    p.on('console', m => { if (m.type() === 'error') errors.push(m.text()) })
  })
  c.on('request', r => assert.equal(new URL(r.url()).hostname, '127.0.0.1'))
  return c
}

async function open(c, url) {
  const page = await c.newPage()
  await page.goto(url)
  await page.waitForFunction(() => document.querySelector('#status').textContent !== 'Connecting…')
  return page
}

async function peer(controller, role) {
  await controller.bringToFront()
  const [page] = await Promise.all([
    controller.context().waitForEvent('page'),
    controller.locator('nav .' + role).click(),
  ])
  await page.waitForLoadState()
  await page.locator('nav [aria-current].connected').waitFor()
  assert.equal(new URL(page.url()).origin, new URL(controller.url()).origin)
  return page
}

function shows(page, selector, text) {
  return page.waitForFunction(([selector, text]) => document.querySelector(selector)?.textContent === text, [selector, text])
}
const screenshot = (p, name) => p.screenshot({ path: 'build/' + name + '.png', fullPage: true })
const frames = page => page.evaluate(() => receipts)
const click = async (page, selector) => {
  await page.bringToFront()
  await page.locator(selector).click()
}
async function signal(synth, sounding) {
  await synth.waitForFunction(on => on ? peak() > 0.003 : peak() === 0, sounding)
  return synth.evaluate(() => peak())
}
async function held(p, synth, count) {
  await shows(p, '#feedback', count + (count === 1 ? ' light' : ' lights') + ' returned')
  await shows(synth, '#voices', count + (count === 1 ? ' voice' : ' voices'))
  assert.equal(await p.locator('#keys .lit').count(), count)
  return signal(synth, count > 0)
}
async function fit(p) {
  const issues = await p.evaluate(() => {
    const bad = []
    for (const e of document.querySelectorAll('body, section, nav a, .bar, #rows, #rows span, button, th, .caption')) {
      const r = e.getBoundingClientRect()
      if (r.right > innerWidth + 1 || r.left < -1 || e.clientWidth + 1 < e.scrollWidth ||
          (e.matches('#rows span') && r.height > 25)) bad.push([e.tagName, e.textContent.slice(0, 40)])
    }
    return bad
  })
  assert.deepEqual(issues, [], 'horizontal overflow or wrap at ' + p.url())
}

async function flow(browser, url) {
  const c = await setup(browser)
  const p = await open(c, url)
  await shows(p, '#routes', '0 active · 3 pending')
  await screenshot(p, 'first')
  let s = await peer(p, 'sequencer')
  const a = await peer(p, 'synth')
  for (const tab of [p, s, a]) await shows(tab, '#routes', '3 active · 0 pending')
  await click(a, '#audio')
  await shows(a, '#audio', 'Mute sound')
  assert.equal(await a.evaluate(() => audioContext.sampleRate), 48000)
  for (const tab of [p, s]) assert.equal(await tab.evaluate(() => !!window.audioContext), false)

  await p.bringToFront()
  await p.keyboard.down('a')
  await held(p, a, 1)
  await p.keyboard.up('a')
  await held(p, a, 0)
  const box = await p.locator('#keys button').nth(1).boundingBox()
  await p.mouse.move(box.x + 10, box.y + 10)
  await p.mouse.down()
  await held(p, a, 1)
  await p.mouse.move(2, 2)
  await p.mouse.up()
  await held(p, a, 0)
  assert.deepEqual((await frames(p)).map(e => e.bytes), [[150, 0, 21], [150, 0, 0], [150, 1, 21], [150, 1, 0]])
  await click(p, '#chord')
  results.chordPeak = await held(p, a, 3)
  await p.waitForTimeout(100)
  await screenshot(p, 'held')
  await a.bringToFront()
  await a.waitForTimeout(90)
  await screenshot(a, 'synth')
  await a.locator('#volume').press('Home')
  await signal(a, false)
  await a.locator('#volume').press('End')
  await signal(a, true)
  await click(a, '#audio')
  // An analyser freezes its last window after close. The page now
  // disconnects the output and closes the entire context on mute.
  await a.waitForFunction(() => audioContext.state === 'closed')
  await click(a, '#audio')
  await held(p, a, 3)

  // A stale duplicate must neither steal a port nor reset held audio.
  const other = await open(c, url + 'sequencer.html')
  await shows(other, '#notice span', 'Already open in another tab')
  await held(p, a, 3)
  const before = (await frames(a)).length
  await s.close()
  await shows(p, '#routes', '1 active · 2 pending')
  results.afterClosePeak = await held(p, a, 0)
  assert.equal((await frames(a)).length, before, 'cleanup generated synthetic MIDI')
  await click(other, '#retry')
  s = other
  await shows(p, '#routes', '3 active · 0 pending')
  await p.waitForTimeout(150)
  assert.equal((await frames(a)).length, before, 'replayed a stale chord')
  await click(p, '#chord') // release the physical latch, legitimate unmatched Off
  await s.waitForFunction(() => receipts.length === 3)
  await held(p, a, 0)
  await click(p, '#chord')
  await held(p, a, 3)
  await click(p, '#chord')
  await held(p, a, 0)
  const mounts = await p.evaluate(() => log.filter(e => e.kind === 'joined' && e.role === 'sequencer').map(e => e.gen))
  assert.equal(mounts.length, 2)
  assert.ok(mounts[1] > mounts[0])
  results.sequencerGenerations = mounts
  results.reconnect = await p.evaluate(() => log.slice().sort((x, y) => x.row - y.row))
  console.log('Three pages, held chord, local PCM, busy binding, closure and reconnect passed')

  const { phrase, pitches } = await import('../web/three/phrase.js')
  const notes = phrase.map(e => e.bytes)
  const lights = notes.map(([status, key]) => [150, pitches.indexOf(key), status === 144 ? 21 : 0])
  await click(s, '#record')
  await click(p, '#phrase')
  await shows(s, '#take', 'Recording · 18 MIDI events')
  await held(p, a, 0)
  await click(s, '#record')
  await shows(s, '#take', 'Your take · 18 MIDI events')
  assert.deepEqual((await frames(s)).slice(-18).map(e => e.bytes), notes)
  assert.deepEqual((await frames(a)).slice(-18).map(e => e.bytes), notes)
  assert.deepEqual((await frames(p)).slice(-18).map(e => e.bytes), lights)
  const old = (await frames(p)).length
  await a.evaluate(capture.arm)
  await click(s, '#replay')
  await held(p, a, 3)
  await screenshot(s, 'recorded')
  await p.waitForFunction(n => receipts.length === n, old + 18)
  results.afterReplayPeak = await held(p, a, 0)
  results.replayFrames = await capture.save(a)
  const replay = (await frames(a)).slice(-18)
  assert.deepEqual(replay.map(e => e.bytes), notes)
  assert.deepEqual(replay.map(e => e.due - replay[0].due), phrase.map(e => e.offset))
  assert.deepEqual((await frames(p)).slice(-18).map(e => e.bytes), lights)
  await click(s, '#restore')
  await shows(s, '#take', 'Demo phrase · 18 MIDI events')
  const [download] = await Promise.all([p.waitForEvent('download'), click(p, '#save')])
  const exported = JSON.parse(fs.readFileSync(await download.path(), 'utf8'))
  assert.ok(exported.every((e, i) => !i || exported[i - 1].row < e.row))
  const dispatched = exported.filter(e => e.seq)
  assert.ok(dispatched.every((e, i) => !i ||
    (dispatched[i - 1].stamp <= e.stamp && dispatched[i - 1].seq <= e.seq)))
  assert.deepEqual(exported.filter(e => e.to === 'pads').slice(-18).map(e => e.bytes), lights)
  results.replay = exported.filter(e => e.kind === 'received').slice(-36)
  console.log('Recorded and replayed all 18 MIDI messages and 18 LED responses in order')

  // Edits apply to subsequent messages. A missing release is audible until Panic.
  await click(p, '#lights-pads')
  await shows(s, '#lights-pads', 'Off')
  await click(p, '#chord')
  await shows(a, '#voices', '3 voices')
  await signal(a, true)
  await shows(p, '#feedback', '0 lights returned')
  await click(s, '#play-voices')
  await shows(p, '#play-voices', 'Off')
  await click(p, '#chord')
  await p.waitForFunction(() => log.filter(e => e.kind === 'unpatched' && e.from === 'play').length >= 3)
  await shows(a, '#voices', '3 voices')
  await signal(a, true)
  await click(a, '#panic')
  await held(p, a, 0)
  await shows(p, '#panic', 'Resume')
  assert.ok(await p.isDisabled('#phrase'))
  await click(p, '#play-voices')
  await click(p, '#lights-pads')
  await click(s, '#panic')
  await held(p, a, 0)
  await click(a, '#keys-voices')
  await shows(p, '#routes', '4 active · 0 pending')
  await click(p, '#chord')
  await shows(a, '#voices', '6 voices')
  await shows(p, '#feedback', '3 lights returned')
  await s.close()
  await held(p, a, 3)
  await click(p, '#chord')
  await held(p, a, 0)
  await click(p, '#keys-voices')
  s = await peer(p, 'sequencer')
  await click(s, '#play-capture')
  await shows(p, '#play-capture', 'Active')
  await click(p, '#chord')
  await a.waitForFunction(() => Number(document.querySelector('#voices').textContent.split(' ')[0]) >= 6)
  await click(p, '#panic')
  await held(p, a, 0)
  await click(p, '#play-capture')
  await click(p, '#panic')
  await p.waitForTimeout(400)
  await held(p, a, 0)
  await shows(p, '#routes', '3 active · 0 pending')
  console.log('Shared edits, missed release, fan-out, scoped detach, feedback return and latched Panic passed')

  for (const tab of [p, s, a]) {
    await tab.bringToFront()
    for (const width of [1280, 870, 690, 390, 350]) {
      await tab.setViewportSize({ width, height: 850 })
      await fit(tab)
      if (width === 390) await screenshot(tab, 'mobile-' + await tab.getAttribute('body', 'data-role'))
    }
  }
  // Release a queued phrase while its old binding is gone. Nothing should leak to the next one.
  await click(p, '#phrase')
  await held(p, a, 3)
  await p.close()
  await shows(s, '#routes', '1 active · 2 pending')
  await shows(a, '#voices', '0 voices')
  await signal(a, false)
  const fresh = await peer(s, 'controller')
  await shows(fresh, '#routes', '3 active · 0 pending')
  await fresh.waitForTimeout(1950)
  assert.equal((await frames(fresh)).length, 0)
  await click(fresh, '#chord')
  await held(fresh, a, 3)
  await a.close()
  await shows(fresh, '#feedback', '0 lights returned')
  const replacement = await peer(fresh, 'synth')
  await shows(replacement, '#voices', '0 voices')
  await shows(replacement, '#audio', 'Mute sound')
  assert.equal(await replacement.evaluate(() => !!window.audioContext), false)
  await click(fresh, '#chord')
  await shows(fresh, '#feedback', '0 lights returned')
  await c.close()
}

async function links(browser, url) {
  const c = await setup(browser, { viewport: { width: 390, height: 844 }, isMobile: true, hasTouch: true })
  for (const page of ['', 'sequencer.html', 'synth.html']) {
    const p = await open(c, url + page)
    const home = p.getByRole('link', { name: 'miniMIDI Labs' })
    if (!page) {
      await p.locator('#keys button').nth(0).tap()
      await p.waitForFunction(() => log.filter(e => e.kind === 'pending').length >= 2)
      await fit(p)
      await screenshot(p, 'touch')
    }
    await home.locator('svg').click()
    await p.waitForURL(new URL('/minimidi', url).href)
    await p.goto(url + page)
    await home.press('Enter')
    await p.waitForURL(new URL('/minimidi', url).href)
    assert.equal(await p.locator('body').textContent(), 'Labs index fixture')
    await p.close()
  }
  await c.close()
  console.log('Phone tap, direct nested paths and both Labs link gestures on each page passed')
}

async function main() {
  proxy.listen(0, '127.0.0.1')
  await once(proxy, 'listening')
  const url = 'http://127.0.0.1:' + proxy.address().port + prefix
  const browser = await chromium.launch({ args: ['--mute-audio'] })
  try {
    results.browser = browser.version()
    await flow(browser, url)
    await links(browser, url)
    assert.deepEqual(errors, [])
    fs.writeFileSync('build/browser.json', JSON.stringify(results, null, 2) + '\n')
  } finally {
    await browser.close()
    proxy.close()
  }
}

main().catch(e => { console.error(e, errors); process.exitCode = 1; proxy.close() })
