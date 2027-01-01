// End-to-end software only. Real SharedWorkers, Firmware Designer compiler,
// Web Tracks and APC panel. Web MIDI is isolated from the operating system.
const { chromium } = require('playwright')
const assert = require('node:assert/strict')
const base = (process.env.DESIGNER_ORIGIN || 'http://127.0.0.1:8115') + '/hardware-design/'
;(async () => {
  const b = await chromium.launch({ args: ['--no-sandbox', '--disable-audio-output'] })
  const ctx = await b.newContext()
  if (process.env.DEDICATED)
    await ctx.addInitScript(() => Object.defineProperty(window, 'SharedWorker', { value: undefined }))
  ctx.setDefaultTimeout(15000)
  const errors = []
  ctx.on('page', (page) =>
    page.on('pageerror', (e) => {
      errors.push(e.message)
      console.error(e)
    }),
  )
  ctx.on('request', (req) => {
    if (/^https?:/.test(req.url()) && new URL(req.url()).hostname !== new URL(base).hostname)
      errors.push(req.url())
  })
  const p = await ctx.newPage()
  await p.addInitScript(() => {
    window.access = {
      inputs: new Map([['keys', { name: 'Keyboard', id: 'keys', state: 'connected' }]]),
      outputs: new Map([
        [
          'c',
          {
            name: 'Circuit Tracks',
            id: 'c',
            state: 'connected',
            send: (m) => window.sent.push([...m]),
          },
        ],
      ]),
    }
    window.sent = []
    window.compiles = 0
    Object.defineProperty(navigator, 'requestMIDIAccess', { value: async () => access })
    window.addEventListener('message', (e) => {
      if (e.data?.result?.bin) {
        window.compiles++
        window.group = e.data.result
      }
    })
    window.AudioContext = class extends AudioContext {
      createAnalyser() {
        return (window.scope = super.createAnalyser())
      }
    }
  })
  async function load(n) {
    await p.goto(base + 'wizard.html?bench=' + n + '&play=1')
    await p.waitForSelector('#stage:visible')
    assert(await p.isHidden('#limits'))
  }
  const open = async (model) => {
    const [tab] = await Promise.all([ctx.waitForEvent('page'), p.click('[data-model=' + model + ']')])
    await tab.waitForFunction(() =>
      document.querySelector('#connection')?.textContent.includes('Connected'),
    )
    if (['player', 'circuitTracks'].includes(model)) await ready(tab)
    return tab
  }
  async function ready(tab) {
    await tab.evaluate(() => circuitApp.samplesReady)
    if (await tab.isVisible('#welcome-go')) await tab.click('#welcome-go')
    else await tab.click('#mode')
    await tab.waitForFunction(() => circuitApp.engine.ctx.state === 'running')
    assert.deepEqual(
      await tab.evaluate(() => [
        circuitApp.projectBank.filter(Boolean).length,
        circuitApp.patchBank.length,
        circuitApp.drums.buffers.filter(Boolean).length,
      ]),
      [16, 128, 64],
    )
  }
  const send = (...data) =>
    p.evaluate((data) => access.inputs.get('keys').onmidimessage({ data }), data)
  const seen = (t) =>
    p.waitForFunction((t) => document.querySelector('#notes').textContent.includes(t), t)
  const press = (tab, status) =>
    tab.evaluate(
      (status) =>
        document.querySelector('#apc').dispatchEvent(
          new CustomEvent('midioutput', {
            detail: { bytes: [status, 60, status === 144 ? 103 : 0], cable: 0 },
          }),
        ),
      status,
    )
  const sound = () =>
    p.waitForFunction(() => {
      const data = new Float32Array(1024)
      window.scope?.getFloatTimeDomainData(data)
      return Math.max(...data) > 0.001
    })
  try {
    await load('25&surfaces=mpkMini3,midiKeys,circuitTracks&mpkKit=1')
    await p.click('#web-midi')
    await p.selectOption('[data-input=midiKeys]', 'keys')
    const a = await open('apc'),
      a2 = await open('apc')
    assert.notEqual(a.url(), a2.url())
    await a.locator('#apc [data-note="66"]').click()
    await a2.waitForFunction(() => !!document.querySelector('#apc').led(66))
    await press(a, 144)
    await seen('C4')
    await sound()
    await press(a2, 144)
    await send(144, 64, 100)
    await seen('E4')
    await press(a, 128)
    await p.waitForTimeout(140)
    assert.match(await p.innerText('#notes'), /C4/)
    await a2.close()
    await p.waitForFunction(() => !document.querySelector('#notes').textContent.includes('C4'))
    await seen('E4')
    await send(128, 64, 0)
    await seen('Ready')
    console.log('Two APCs, returned LED, overlapping keys, Web MIDI and detach passed')
    const mpk = await open('mpkMini3')
    await mpk.locator('#pads button').nth(4).click()
    await p.waitForFunction(() =>
      document.querySelector('#web-traffic').textContent.includes('Ch 10 · Note 36'),
    )
    await mpk.locator('#knobs input').first().press('ArrowRight')
    await p.waitForFunction(() => document.querySelector('#web-traffic').textContent.includes('CC 70'))
    const circuit = await open('circuitTracks')
    await circuit.evaluate(() => circuitApp.liveNoteOn(67, 93))
    await seen('G4')
    await sound()
    assert.equal(await circuit.evaluate(() => circuitApp.synthTracks[0].voices.length), 0)
    await circuit.evaluate(() => circuitApp.liveNoteOff(67))
    await seen('Ready')
    assert.equal(await p.evaluate(() => compiles), 1)
    console.log('MPK pads and CC, Web Tracks controller and compiled synth passed')
    await Promise.all([a, mpk, circuit].map((t) => t.close()))
    await load('26')
    assert(await p.evaluate(() => group.direct))
    await p.click('#web-midi')
    await p.selectOption('[data-input=midiIn]', 'keys')
    await p.selectOption('#web-notes', 'c')
    const player = await open('player'),
      source = await open('circuitTracks')
    await send(145, 65, 112)
    await send(177, 80, 54)
    await player.waitForFunction(
      () =>
        circuitApp.synthTracks[1].voices.some((v) => !v.released && v.note === 65) &&
        circuitApp.synthTracks[1].macroPositions[0] === 54,
    )
    await send(129, 65, 23)
    await player.waitForFunction(() => circuitApp.synthTracks[1].voices.every((v) => v.released))
    await send(153, 60, 92)
    await send(137, 60, 0)
    assert.deepEqual(await p.evaluate(() => sent), [
      [145, 65, 112],
      [177, 80, 54],
      [129, 65, 23],
      [153, 60, 92],
      [137, 60, 0],
    ])
    assert.equal(
      await p.evaluate(() => {
        const a = new Float32Array(1024)
        scope.getFloatTimeDomainData(a)
        return Math.max(...a.map(Math.abs))
      }),
      0,
    )
    const stream = [
      [192, 7],
      [208, 38],
      [161, 67, 109],
      [225, 33, 66],
      [242, 15, 2],
      [250],
      [248],
      [251],
      [252],
    ]
    for (const event of stream) await send(...event)
    assert.deepEqual(await p.evaluate(() => sent.slice(5)), stream)
    await send(176, 64, 127)
    await send(144, 60, 101)
    await p.click('#panic')
    assert.deepEqual(await p.evaluate(() => sent.slice(-2)), [
      [128, 60, 0],
      [176, 64, 0],
    ])
    await p.evaluate(() => (sent.length = 0))
    await source.evaluate(() => circuitApp.loadProjectFromBank(0))
    await source.click('#btn-play')
    await p.waitForFunction(() => sent.length > 10)
    await source.click('#btn-play')
    await seen('Ready')
    await p.waitForTimeout(250)
    assert.equal(await p.evaluate(() => compiles), 1)
    console.log(
      'Silent C++ bridge, MIDI channels, CC, note-off velocity, drum hits, Web Tracks sequence and player passed',
    )
    await player.close()
    await source.close()
    await p.goto(base + 'webtracks/')
    await p.waitForFunction(() => window.circuitApp)
    await ready(p)
    assert(
      await p.evaluate(() => {
        circuitApp.liveNoteOn(60)
        return !circuitApp.engine.tx && circuitApp.synthTracks[0].voices.length > 0
      }),
    )
    await p.evaluate(() => circuitApp.liveNoteOff(60))
    assert.deepEqual(errors, [])
    console.log(
      'Standalone Web Tracks, 16 projects, 128 patches, 64 samples and local-only requests passed',
    )
  } catch (e) {
    console.error(
      (await p.innerText('body')).slice(0, 840),
      await p.evaluate(() => window.sent?.slice(-10)),
    )
    throw e
  } finally {
    await b.close()
  }
})()
