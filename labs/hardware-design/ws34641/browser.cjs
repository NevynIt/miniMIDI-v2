// Feed an Arm replay through an isolated Web Serial stream.
const { chromium } = require('playwright')
const assert = require('node:assert/strict')
const fs = require('node:fs')
const bytes = fs.readFileSync(process.argv[2]).toString('base64')
const base = process.env.DESIGNER_ORIGIN || 'http://127.0.0.1:8115'
;(async () => {
  const b = await chromium.launch({ args: ['--disable-audio-output', '--no-sandbox'] })
  const ctx = await b.newContext({ viewport: { width: 1250, height: 950 } })
  const errors = []
  ctx.on('page', (t) =>
    t.on('pageerror', (e) => {
      errors.push(e.message)
      console.error(e)
    }),
  )
  const p = await ctx.newPage()
  p.setDefaultTimeout(11000)
  try {
    await p.addInitScript((raw) => {
      const data = Uint8Array.from(atob(raw), (c) => c.charCodeAt(0))
      window.out = []
      let timer
      Object.defineProperty(navigator, 'serial', {
        value: {
          requestPort: async () => ({
            async open() {},
            async close() {
              clearInterval(timer)
            },
            readable: new ReadableStream({
              start(c) {
                c.enqueue(new Uint8Array([0, 12, 24, 89]))
                let pos = 0,
                  seq = 0
                timer = setInterval(() => {
                  const end = Math.min(data.length, pos + 2048)
                  const frame = data.slice(pos, end)
                  for (let i = (128 - (pos % 128)) % 128; i < frame.length; i += 128)
                    if (i + 6 < frame.length) {
                      frame[i + 6] = 3 | (1 << 3) | 32
                      frame[i + 4] = seq++ & 255
                    }
                  c.enqueue(frame.slice(0, 177))
                  c.enqueue(frame.slice(177))
                  pos = end + 2048 > data.length ? 0 : end
                }, 16)
              },
              cancel() {
                clearInterval(timer)
              },
            }),
            writable: new WritableStream({
              write(msg) {
                window.out.push([...msg])
              },
            }),
          }),
        },
      })
      window.AudioContext = class extends AudioContext {
        createGain() {
          const g = super.createGain()
          g.connect((window.scope = super.createAnalyser()))
          return g
        }
      }
    }, bytes)
    await p.goto(base + '/hardware-design/board.html')
    await p.click('#connect')
    await p.click('#sound:enabled')
    await p.waitForFunction(() => {
      const v = new Float32Array(512)
      scope?.getFloatTimeDomainData(v)
      return Math.max(...v) > 0.001
    })
    await p.locator('#apc .pad[aria-label="FM bell"]').waitFor()
    await p.waitForTimeout(500)
    assert.match(await p.innerText('#bridge'), /Rack events → PC · PC → hub MIDI output/)
    if (process.env.PIZERO) {
      await p.waitForSelector('#usbRoutes article:nth-child(7)')
      const last = p.locator('#usbRoutes article').filter({ hasText: 'Hub port 7' })
      await last.locator('select').nth(1).selectOption('3')
      await p.waitForFunction(() => out.some((e) => e[1] === 12 && e[3] === 97 && e[4] === 3))
    }
    if (process.argv[3]) await p.screenshot({ path: process.argv[3] })
    await p.locator('#apc .pad').nth(9).click()
    await p.waitForFunction(() => out.some((e) => e[1] === 1 && e[3] === 25))
    const open = async (model) => {
      const [tab] = await Promise.all([
        ctx.waitForEvent('page'),
        p.click('[data-model=' + model + ']'),
      ])
      await tab.waitForFunction(() =>
        document.querySelector('#connection')?.textContent.includes('Connected'),
      )
      return tab
    }
    const a = await open('apc')
    const m = await open('mpkMini3')
    await a.locator('#apc [data-note="66"]').click()
    await m.locator('#pads button').nth(4).click()
    await p.waitForFunction(
      () =>
        out.some((e) => e[1] === 1 && e[3] === 66) &&
        out.some((e) => e[1] === 2 && e[2] === 153 && e[3] === 36),
    )
    const t = await open('circuitTracks')
    await t.evaluate(() => circuitApp.samplesReady)
    if (await t.isVisible('#welcome-go')) await t.click('#welcome-go')
    else await t.click('#mode')
    await t.evaluate(() => circuitApp.liveNoteOn(67, 93))
    await p.waitForFunction(() => out.some((e) => e[1] === 3 && e[2] === 144 && e[3] === 67))
    await t.evaluate(() => circuitApp.liveNoteOff(67))
    await t.close()
    await a.close()
    await m.close()
    for (const width of [320, 390, 800, 1280]) {
      await p.setViewportSize({ width, height: 800 })
      assert(
        await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth),
        'layout ' + width,
      )
    }
    await p.click('#panic')
    await p.waitForFunction(() => out.some((e) => e[1] === 15))
    await p.click('#connect')
    await p.waitForSelector('#connect:enabled')
    assert.equal(await p.innerText('#state'), 'Disconnected')
    assert(await p.isHidden('#bridge'))
    assert.deepEqual(errors, [])
    console.log(
      'Board Live · fragmented MMR1, PCM, panel, detached APC, MPK, Tracks, four widths, panic and disconnect passed',
    )
  } catch (e) {
    console.error((await p.innerText('body')).slice(0, 690))
    throw e
  } finally {
    await b.close()
  }
})()
