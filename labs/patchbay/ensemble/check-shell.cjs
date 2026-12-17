// Optional test of an already assembled Ensemble directory, read-only.
// Only the transport and device replies are stubbed. All page scripts run.
const assert = require('node:assert/strict')
const fs = require('node:fs')
const path = require('node:path')
const { pathToFileURL } = require('node:url')
const { chromium } = require('playwright')
async function run() {
  const dir = process.argv[2]
  if (!dir) throw Error('Provide the folder containing PATCH.HTM and BUILD.JS')
  const target = path.join(dir, 'PATCH.HTM')
  const fragment = fs.readFileSync(path.join(__dirname, 'page.html'), 'utf8')
  assert(fs.readFileSync(target, 'utf8').includes(fragment.trim()), 'Shell has a different Patchbay page')
  const b = await chromium.launch({ args: ['--disable-audio-output', '--no-sandbox'] })
  try {
    const p = await b.newPage({ viewport: { width: 1250, height: 1040 } })
    p.setDefaultTimeout(3600)
    const errors = []
    p.on('pageerror', (e) => errors.push(String(e)))
    p.on('console', (m) => {
      if (m.type() === 'error') errors.push(m.text())
    })
    p.on('request', (req) => {
      if (/^https?:/.test(req.url())) errors.push(req.url())
    })
    await p.context().setOffline(true)
    await p.addInitScript(() => {
      const s = {
        routes: [1, 2, 4, 4, 4, 4, 2, 1, 8, 1],
        audio: [1, 2, 3, 3, 3, 3],
        fx: [0, 0, 0],
        engine: [1, 1, 1, 0],
        seq: [1, 0, 120, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
        duet: [0, 0, 1, 0, 0, 0],
        knobs: [0, 0],
        images: [0, 0, 0],
        mhz: 125,
        miss: 0,
        drops: 0,
        under: 0,
        over: 0,
        maxBlockUs: 0,
      }
      window.commands = []
      Object.defineProperty(navigator, 'serial', {
        value: {
          requestPort: async () => {
            let reader
            return {
              open: async () => {},
              setSignals: async () => {},
              close: async () => {},
              readable: new ReadableStream({
                start(c) {
                  reader = c
                },
              }),
              writable: new WritableStream({
                write(buf) {
                  const cmd = new TextDecoder().decode(buf).trim()
                  if (!cmd.startsWith('@')) return
                  const [op, ...values] = cmd.slice(1).split(' ')
                  const [row, m] = values.map(Number)
                  if (op === 'audio') s.audio[row] = m
                  if (op === 'wire') s.routes[row] = m
                  if (op === 'start') s.seq[1] = 1
                  if (op === 'fx') s.fx = values.map(Number)
                  if (op !== 'status') commands.push(cmd)
                  reader.enqueue(
                    new TextEncoder().encode('\x1e' + (op === 'status' ? JSON.stringify(s) : 'OK') + '\n'),
                  )
                },
              }),
            }
          },
        },
      })
      Object.defineProperty(navigator, 'mediaDevices', { value: undefined })
    })
    await p.goto(pathToFileURL(target).href)
    await p.waitForSelector('#patchbay:visible')
    assert.equal(await p.locator('#patchbay .pb-cell').count(), 62)
    await p.click('#plug')
    await p.click('#patchbay [data-pb=play]')
    await p.locator('#patchbay [data-pb=midi] .pb-cell').nth(1).click()
    await p.locator('#patchbay [data-pb=scenes] button').nth(1).click()
    await p.waitForFunction(() => Ensemble.status?.fx[1] === 84 && Ensemble.status?.routes[0] === 3)
    assert.deepEqual(
      await p.evaluate(() => commands.filter((line) => /^@(start|wire|audio|fx)\b/.test(line))),
      ['@start', '@wire 0 3', '@audio 2 1', '@audio 3 1', '@audio 5 2', '@fx 1 84 1'],
    )
    await p.evaluate(() => (location.hash = 'synth'))
    await p.waitForSelector('#synth:visible')
    await p.evaluate(() => (location.hash = 'patchbay'))
    await p.waitForSelector('#patchbay:visible')
    await p.click('#plug')
    await p.waitForSelector('#patchbay [data-pb=play]:disabled')
    assert.deepEqual(errors, [])
    console.log(
      'PASS assembled Ensemble · PATCH.HTM · connect · start · wire · Echo answers · status · navigation · disconnect',
    )
  } finally {
    await b.close()
  }
}
run().catch((e) => {
  console.error(e)
  process.exitCode = 1
})
