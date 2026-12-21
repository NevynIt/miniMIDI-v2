// Run from labs/patchbay after cmake --build build and tools/web.sh.
const { chromium } = require('playwright')
const { execFileSync } = require('node:child_process')
const { pathToFileURL } = require('node:url')
const fs = require('node:fs')
const assert = require('node:assert/strict')
const pageFile = 'artifacts/Night-Ferry.html',
  wavFile = 'build/night-ferry.wav'

function compareTour() {
  execFileSync('build/ferry', [wavFile], { stdio: 'inherit' })
  const wav = fs.readFileSync(wavFile)
  assert.equal(wav.length, 44 + 768000 * 4)
  const html = fs.readFileSync(pageFile, 'utf8')
  assert(!/getUserMedia|navigator\.serial|requestMIDIAccess/.test(html))
  const wasm = Buffer.from(html.match(/atob\('([A-Za-z0-9+/=]+)'\)/)[1], 'base64')
  const module = new WebAssembly.Module(wasm)
  assert.deepEqual(WebAssembly.Module.imports(module), [])
  const x = new WebAssembly.Instance(module).exports
  x._initialize()
  assert(x.ferry_init())
  const block = new Uint8Array(x.memory.buffer, x.ferry_out(), 256)
  for (let offset = 44; offset < wav.length; offset += 256) {
    assert(x.ferry_tick())
    assert.equal(Buffer.compare(block, wav.subarray(offset, offset + 256)), 0, 'PCM at byte ' + offset)
  }
  console.log('PASS bit-exact native and embedded WASM tour, 12,000 blocks')
}

async function play(browser, fallback) {
  const page = await browser.newPage({ viewport: { width: 1250, height: 1010 } })
  try {
    page.setDefaultTimeout(5000)
    const errors = []
    page.on('pageerror', (e) => errors.push(String(e)))
    page.on('request', (req) => {
      if (/^https?:/.test(req.url())) errors.push(req.url())
    })
    await page.context().setOffline(true)
    await page.addInitScript((fallback) => {
      // Inspect the audio stream going to the null output, independent of the UI.
      if (fallback)
        Object.defineProperty(AudioContext.prototype, 'audioWorklet', {
          get() {
            return null
          },
        })
      window.AudioContext = class extends window.AudioContext {
        constructor(options) {
          super({ ...options, sinkId: { type: 'none' } })
          if (this.sinkId?.type !== 'none') throw Error('A silent output is required.')
        }
      }
      const connect = AudioNode.prototype.connect
      AudioNode.prototype.connect = function (target, ...args) {
        if (target !== this.context.destination) return connect.call(this, target, ...args)
        const node = this
        const meter = node.context.createAnalyser()
        meter.fftSize = 2048
        node.connect(meter)
        const samples = new Float32Array(meter.fftSize)
        window.peak = () => {
          meter.getFloatTimeDomainData(samples)
          return Math.max(...samples)
        }
        return connect.call(this, target, ...args)
      }
      window.starts = 0
      if (window.AudioWorkletNode)
        window.AudioWorkletNode = class extends AudioWorkletNode {
          constructor(...args) {
            super(...args)
            window.starts++
          }
        }
    }, fallback)
    await page.goto(pathToFileURL(pageFile).href)
    const click = (s) => page.locator(s).click()
    const pressed = (s, v = true) => page.waitForSelector(s + '[aria-pressed="' + v + '"]')
    const sound = () => page.waitForFunction(() => window.peak?.() > 0.005)
    const silent = () => page.waitForFunction(() => window.peak?.() === 0)
    await click('#connect')
    await pressed('#tour')
    await silent()
    await click('#play')
    await sound()
    assert.equal(await page.evaluate(() => window.starts), fallback ? 0 : 1)
    await click('#scenes button:last-child')
    await pressed('#audio .delay')
    await pressed('#tour', false)
    if (!fallback) await page.screenshot({ path: 'build/night-ferry.png', fullPage: true })
    await click('#play')
    await page.waitForSelector('#play:text-is("Play")')
    await page.keyboard.press('Escape')
    await pressed('#panic')
    await silent()
    await click('#audio .delay')
    await pressed('#audio .delay', false)
    await click('#panic')
    await pressed('#panic', false)
    await silent()
    await click('#midi button[aria-label="Keys A to MIDI A"]')
    await pressed('#midi button[aria-label="Keys A to MIDI A"]')
    await page.keyboard.down('a')
    await sound()
    await page.waitForSelector('#stats:has-text("C4 × 1")')
    await page.keyboard.up('a')
    await click('#panic')
    await pressed('#panic')
    await silent()
    await click('#panic')
    await pressed('#panic', false)
    await page.setInputFiles('#file', wavFile)
    await page.waitForSelector('#monitor:visible')
    await silent()
    await click('#audio button[aria-label="Playback L to Right"]')
    await sound()
    await click('#remove')
    await silent()
    await click('#tour')
    await pressed('#tour')
    await click('#play')
    await sound()
    await click('#connect')
    await pressed('#connect', false)
    await silent()
    await page.waitForSelector('#play:text-is("Stop")')
    await page.setViewportSize({ width: 350, height: 840 })
    await click('#connect')
    await sound()
    assert(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth))
    assert.deepEqual(errors, [])
    console.log(
      'PASS offline ' +
        (fallback ? 'fallback' : 'AudioWorklet') +
        ' · output signal · feedback · Panic · MIDI monitor · isolated file · mute while playing',
    )
  } finally {
    await page.close()
  }
}
async function run() {
  compareTour()
  const browser = await chromium.launch({ args: ['--mute-audio', '--disable-background-networking'] })
  try {
    await play(browser, false)
    await play(browser, true)
  } finally {
    await browser.close()
  }
}
run().catch((e) => {
  console.error(e)
  process.exitCode = 1
})
