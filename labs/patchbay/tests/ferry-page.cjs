// Run after building the host and both UF2s. Use --source for web-only changes.
// No Web Serial or audio device calls reach the OS. The C++ player reads stdin.
const { chromium } = require('playwright')
const { spawn } = require('node:child_process')
const { createInterface } = require('node:readline')
const { pathToFileURL } = require('node:url')
const fs = require('node:fs')
const assert = require('node:assert/strict')
async function run() {
  const source = process.argv.includes('--source')
  if (!source) {
    const html = fs.readFileSync('pico/start.html')
    for (const board of ['pico', 'pico2'])
      assert.deepEqual(fs.readFileSync('build-ferry-' + board + '/disk/START.HTM'), html)
  }
  const browser = await chromium.launch({ args: ['--mute-audio', '--disable-audio-output'] })
  const player = spawn('build/ferry', ['--serial'], { stdio: ['pipe', 'pipe', 'inherit'] })
  try {
    const log = [],
      errors = [],
      requests = []
    let last,
      reply,
      refuse = false
    createInterface({ input: player.stdout }).on('line', (line) => {
      if (line.startsWith('{')) last = JSON.parse(line)
      const done = reply
      reply = null
      done(line + '\n')
    })
    const p = await browser.newPage({ viewport: { width: 1250, height: 990 } })
    p.setDefaultTimeout(4200)
    p.on('pageerror', (e) => errors.push(String(e)))
    p.on('request', (req) => {
      if (/^https?:/.test(req.url())) requests.push(req.url())
    })
    await p.context().setOffline(true)
    await p.exposeFunction('exchange', async (line) => {
      assert.equal(reply == null, true, 'overlapping serial exchanges')
      log.push(line.trim())
      if (refuse && line.startsWith('audio ')) {
        refuse = false
        return 'ERR\n'
      }
      return new Promise((resolve) => {
        reply = resolve
        player.stdin.write(line)
      })
    })
    await p.addInitScript(() => {
      Object.defineProperty(navigator, 'serial', {
        value: {
          requestPort: async ({ filters: [filter] }) => {
            if (filter.usbVendorId !== 0xcafe || filter.usbProductId !== 0x4052) throw Error('wrong profile')
            let stream, ready
            return {
              open: async () => {},
              setSignals: async ({ dataTerminalReady }) => {
                ready = dataTerminalReady
              },
              close: async () => {},
              readable: new ReadableStream({
                start(c) {
                  stream = c
                  window.drop = () => c.close()
                },
              }),
              writable: new WritableStream({
                async write(bytes) {
                  if (!ready) throw Error('missing DTR')
                  const line = new TextDecoder().decode(bytes)
                  const result = window.wrong ? '{}\n' : await window.exchange(line)
                  const data = new TextEncoder().encode(result)
                  stream.enqueue(data.slice(0, 2))
                  stream.enqueue(data.slice(2))
                },
              }),
            }
          },
        },
      })
      window.media = []
      Object.defineProperty(navigator, 'mediaDevices', {
        value: {
          getUserMedia: async (opts) => {
            media.push(opts)
            return {
              getTracks: () => [
                {
                  stop() {
                    media.push('stopped')
                  },
                },
              ],
              getAudioTracks: () => [{}],
            }
          },
          enumerateDevices: async () => [
            { kind: 'audioinput', label: 'Microphone', deviceId: 'mic' },
            { kind: 'audioinput', label: 'miniMIDI Night Ferry', deviceId: 'capture' },
            { kind: 'audiooutput', label: 'LineOut (mM_Sound)', deviceId: 'playback' },
            { kind: 'audiooutput', label: 'Headphones', deviceId: 'headphones' },
          ],
        },
      })
      window.AudioContext = class {
        async setSinkId(id) {
          media.push(id)
        }
        async resume() {}
        async close() {}
        createGain() {
          return { gain: {}, connect() {} }
        }
        createMediaStreamSource() {
          return { connect: (gain) => gain }
        }
      }
    })
    await p.goto(pathToFileURL(source ? 'pico/start.html' : 'build-ferry-pico/disk/START.HTM').href)
    assert.equal(await p.getByRole('link', {name:'miniMIDI Labs'}).getAttribute('href'), '/minimidi')
    assert.equal(await p.textContent('#listen'), 'Enable sound')
    const click = (s) => p.locator(s).click()
    const pressed = (s, v = true) => p.waitForSelector(s + '[aria-pressed="' + v + '"]')
    const ready = () => p.waitForSelector('#panic:enabled')
    const off = () => p.waitForSelector('#panic:disabled')
    await off()
    assert.equal(await p.locator('.grid button').count(), 57)
    await p.evaluate(() => (window.wrong = true))
    await click('#connect')
    await p.waitForSelector('#status:has-text("Night Ferry")')
    assert.equal(await p.isDisabled('#panic'), true)
    await p.evaluate(() => (window.wrong = false))
    await click('#connect')
    await ready()
    await pressed('#tour')
    await pressed('#scenes button:first-child')
    await click('#scenes button:last-child')
    await pressed('#audio button.delay')
    await pressed('#tour', false)
    assert.equal(last.ferry[7], 1)
    await p.evaluate(() => (document.querySelector('#status').hidden = true))
    for (const width of [1250, 960, 760, 495, 350]) {
      await p.setViewportSize({ width, height: 990 })
      assert(await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth), 'layout ' + width)
      if ([1250, 350].includes(width))
        await p.screenshot({ path: 'build/ferry-' + width + '.png', fullPage: true })
    }
    await p.setViewportSize({ width: 1250, height: 990 })
    await p.evaluate(() => {
      let el = document.querySelectorAll('#midi button')
      el[4].click()
      el[5].click()
    })
    await p.waitForFunction(
      () =>
        document.querySelectorAll('#midi button:nth-of-type(-n+6)[aria-pressed=true]:not([data-pending])')
          .length === 3,
    )
    assert.equal(last.midi[0], 49)
    await click('#swap')
    await p.waitForFunction(
      () =>
        document.querySelector('#audio button.delay[aria-pressed=true]') &&
        document.querySelectorAll('#audio button')[7].getAttribute('aria-pressed') === 'true',
    )
    assert.equal(last.audio[2], 2)
    await click('#fifth')
    await pressed('#fifth')
    const pad = p.locator('#keys button').first()
    await pad.focus()
    await p.keyboard.down('Enter')
    await p.keyboard.up('Enter')
    await p.waitForTimeout(140)
    assert.deepEqual(
      log.filter((x) => x.startsWith('key ')),
      ['key 1 60 94', 'key 1 60 0'],
    )
    await p.keyboard.down('j')
    await p.keyboard.down('a')
    assert.equal(await p.locator('#keys .down').count(), 2)
    await p.keyboard.up('j')
    await p.keyboard.up('a')
    await p.waitForTimeout(140)
    assert.deepEqual(log.filter((x) => x.startsWith('key ')).slice(-4), [
      'key 2 50 94',
      'key 1 60 94',
      'key 2 50 0',
      'key 1 60 0',
    ])
    await p.locator('#mix').fill('32')
    await p.waitForTimeout(200)
    assert.equal(last.ferry[5], 32)
    refuse = true
    await click('#audio button:first-of-type')
    await p.waitForSelector('#status:has-text("declined")')
    await pressed('#audio button:first-of-type', false)
    await p.keyboard.press('Escape')
    await pressed('#panic')
    assert.deepEqual(last.levels, [0, 0])
    await click('#audio .delay')
    await pressed('#audio .delay', false)
    await click('#panic')
    await pressed('#panic', false)
    assert.equal(last.ferry[7], 0)
    await click('#play')
    await p.waitForSelector('#play:text-is("Play")')
    await click('#play')
    await p.waitForSelector('#play:text-is("Stop")')
    await click('#tour')
    await pressed('#tour')
    await click('#listen')
    assert.equal(await p.locator('#device option').count(), 1)
    assert.equal(await p.locator('#speaker option').count(), 1)
    await click('#hear')
    await pressed('#listen')
    assert.equal(await p.textContent('#listen'), 'Mute sound')
    await click('#listen')
    await pressed('#listen', false)
    assert.equal(await p.textContent('#listen'), 'Enable sound')
    const media = await p.evaluate(() => window.media)
    assert.deepEqual(media.slice(0, 3), [{ audio: true }, 'stopped', 'headphones'])
    assert.equal(media[3].audio.deviceId.exact, 'capture')
    assert.equal(media[4], 'stopped')
    await click('#connect')
    await off()
    assert.equal(last.ferry[2], 1)
    await click('#connect')
    await ready()
    await p.evaluate(() => window.drop())
    await off()
    assert.deepEqual(errors, [])
    assert.deepEqual(requests, [])
    console.log(
      'PASS onboard page · ' + (source ? 'source' : 'both disks') +
        ' · C++ virtual cable · 57 pads · bad identity · feedback · rapid taps · notes · mix · rejection · panic · reconnect · monitor isolation · 350–1250px',
    )
  } finally {
    player.stdin.end()
    await browser.close()
  }
}
run().catch((e) => {
  console.error(e)
  process.exitCode = 1
})
