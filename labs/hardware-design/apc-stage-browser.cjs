const assert = require('node:assert/strict')
const { chromium } = require('playwright')
const fs = require('node:fs/promises')
const base = (process.env.DESIGNER_ORIGIN || 'http://127.0.0.1:8115') + '/hardware-design/'
;(async () => {
  const b = await chromium.launch({ args: ['--no-sandbox', '--disable-audio-output'] })
  const errors = []
  const p = await b.newPage({ viewport: { width: 390, height: 854 }, hasTouch: true })
  p.setDefaultTimeout(20000)
  p.on('pageerror', (e) => errors.push(String(e)))
  await p.addInitScript(() => {
    window.AudioContext = class extends AudioContext {
      createAnalyser() {
        return (window.meter = super.createAnalyser())
      }
    }
  })
  const open = async (query) => {
    await p.goto(base + 'wizard.html?bench=' + query + '&play=1')
    await p.waitForSelector('#stage:visible')
    if ((await p.getAttribute('#advanced', 'aria-expanded')) === 'false') await p.click('#advanced')
    await p.waitForSelector('#apc:visible')
  }
  const click = (s) => p.click(s)
  const text = (s) => p.innerText(s)
  const seen = (s, t) =>
    p.waitForFunction(([s, t]) => document.querySelector(s)?.textContent.includes(t), [s, t])
  const pad = (n) => p.locator('#apc .pad').nth(n)
  const label = (n) => pad(n).getAttribute('aria-label')
  const tab = async (name) => {
    await p.locator('#apcTabs').getByRole('button', { name, exact: true }).click()
    await seen('#apcTabs [aria-pressed=true]', name)
  }
  const save = async (selector, page = p) => {
    const [file] = await Promise.all([page.waitForEvent('download'), page.click(selector)])
    return fs.readFile(await file.path())
  }
  const sound = () =>
    p.waitForFunction(() => {
      const a = new Float32Array(1024)
      window.meter?.getFloatTimeDomainData(a)
      return Math.max(...a) > 0.001
    })
  try {
    await open('50&view=32')
    assert.equal(await p.inputValue('#limits'), 'rack')
    assert.match(await text('#budget'), /520 KiB/)
    assert.match(await text('#apcSlot'), /MIDI 1/)
    assert.match(await text('#apcHint'), /Tap a step/)
    const before = await save('#rack')
    const pages = ['Play A', 'Play B', 'Assign', '32 steps', 'MIDI', 'Audio', 'Files', 'System']
    assert.deepEqual(await p.locator('#apcTabs button').allTextContents(), pages)
    for (const name of pages) await tab(name)
    await tab('Play A')
    await click('#apcChord')
    await sound()
    await seen('#notes', 'E4')
    await pad(8).click()
    await seen('#apcSlot', 'Silent')
    await pad(8).click()
    await seen('#apcSlot', 'MIDI 1')
    await tab('Play B')
    await pad(24).click()
    await seen('#apcSlot', '1 note in')
    await pad(27).click()
    await seen('#apcSlot', '4 notes')
    await click('#panic')
    await tab('32 steps')
    assert.match(await label(0), /Slot 01/)
    for (let i = 0; i < 32; i++) assert.match(await label(8 + i), new RegExp('^Step ' + (i + 1) + ' ·'))
    await click('#apc [data-note="66"]')
    await seen('#apcHint', 'Beat')
    await tab('32 steps')
    await click('#apc [data-note="71"]')
    await p.waitForSelector('#apc [aria-label="Slot 09"]')
    await click('#apc [data-note="70"]')
    await click('#apc [data-note="85"]')
    await seen('#apcHint', 'Pattern D')
    await pad(12).click()
    await p.waitForSelector('#apc [aria-label="Step 5 · Lit"]')
    await click('#apc .play')
    await seen('#notes', '05 /')
    await sound()
    await click('#apc .play')
    await seen('#playLoop', 'Play loop')
    const r = await pad(18).boundingBox()
    await p.mouse.move(r.x + 5, r.y + 5)
    await p.mouse.down()
    await p.waitForTimeout(630)
    await p.keyboard.press('q')
    await p.mouse.up()
    await p.waitForSelector('#apc [aria-label="Step 11 · Lit"]')
    await click('#apc [data-note="82"]')
    await click('#apc .play')
    await sound()
    if (process.env.APC_IMAGE) await p.locator('#stage').screenshot({ path: process.env.APC_IMAGE })
    await click('#panic')
    assert.deepEqual(await save('#rack'), before)
    console.log(
      'APC pages, banks, MIDI register routing, firmware polyphony, steps, held edit, transport, original YAML passed',
    )
    await p.selectOption('#limits', 'browser')
    await seen('#apcUsage', '48 voices')
    await tab('Play A')
    await pad(31).click()
    await seen('#apcSlot', '8 notes')
    await tab('Assign')
    await pad(8).click()
    await pad(28).click()
    await tab('Play A')
    await seen('#apcSlot', 'Kit')
    assert.equal(await p.locator('#apc .key[data-drum]').count(), 25)
    await click('#apcChord')
    await sound()
    await click('#panic')
    // Edit the actual C++ project in Firmware Designer. Reload its result
    // into the same mounted controller, with no change to wizard code.
    const node = await p.locator('#apc').elementHandle()
    const editor = await b.newPage()
    editor.on('pageerror', (e) => errors.push(String(e)))
    await editor.goto(await p.getAttribute('#apcEditor', 'href'))
    await editor.locator('#tabs button').filter({ hasText: 'engine.hpp' }).click()
    const src = await editor.inputValue('#code')
    assert.match(src, /bpm=108\+/)
    await editor.fill('#code', src.replace('bpm=108+', 'bpm=137+'))
    await editor.click('#build')
    await editor.waitForSelector('#wasm:visible', { timeout: 90000 })
    const buffer = await save('#wasm', editor)
    await editor.close()
    await p.setInputFiles('#apcBuild', {
      name: 'instrument.wasm',
      mimeType: 'application/wasm',
      buffer,
    })
    await seen('#apcBpm', '137 BPM')
    assert(await node.evaluate((el) => el === document.querySelector('#apc')))
    await tab('32 steps')
    await click('#playLoop')
    await sound()
    await click('#panic')
    await p.setInputFiles('#apcBuild', {
      name: 'invalid.wasm',
      mimeType: 'application/wasm',
      buffer: Buffer.from('bad'),
    })
    await seen('#stageMessage', 'Cannot load')
    assert.match(await text('#apcBpm'), /137 BPM/)
    await p.selectOption('#limits', 'custom-rack')
    await tab('Assign')
    await pad(8).click()
    await pad(32).click()
    await tab('Play A')
    await seen('#apcSlot', 'MIDI 1')
    await click('#apcChord')
    await sound()
    await seen('#notes', 'E4')
    await click('#panic')
    console.log('C++ editor rebuild and reload, same panel at 137 BPM, rejected invalid replacement')
    await p.selectOption('#limits', 'rack')
    await seen('#apcBpm', '120 BPM')
    await click('#back')
    assert.equal(await p.isVisible('#stage'), false)
    await click('button[data-module="apcMk2"]')
    await click('#next')
    await p.waitForSelector('#stage:visible')
    assert.equal(await p.isVisible('#apcPanel'), false)
    await click('#back')
    await click('button[data-module="apc"]')
    await click('button[data-module="sound.felt"]')
    await click('#next')
    await p.waitForSelector('#stage:visible')
    if ((await p.getAttribute('#advanced', 'aria-expanded')) === 'false') await p.click('#advanced')
    await p.waitForSelector('#apc:visible')
    await seen('#instrument', 'Piano')
    assert.doesNotMatch(await text('#instrument'), /Felt/)
    await tab('Play A')
    await pad(29).click()
    await pad(9).click()
    await seen('#instrument', 'Piano + Felt')
    await click('#apcChord')
    await sound()
    await click('#panic')
    await open('34')
    assert.equal(await p.inputValue('#limits'), 'rack')
    assert.match(await text('#budget'), /MIDI bridge/)
    await click('#apcChord')
    await seen('#notes', 'E4')
    assert.equal(
      await p.evaluate(() => {
        const a = new Float32Array(1024)
        window.meter.getFloatTimeDomainData(a)
        return Math.max(...a.map(Math.abs))
      }),
      0,
    )
    assert.doesNotMatch((await save('#rack')).toString(), /sound[.]/)
    await open('46')
    assert.match(await text('#budget'), /No board timing profile/)
    assert.match(await text('#midiControls'), /Room/)
    await open('25')
    assert.equal(await p.inputValue('#limits'), 'rack')
    await tab('32 steps')
    for (const width of [320, 390, 680, 851, 1100]) {
      await p.setViewportSize({ width, height: 800 })
      assert(
        await p.evaluate(
          () =>
            document.documentElement.scrollWidth <= innerWidth &&
            document.querySelector('#stage').scrollWidth <=
              document.querySelector('#stage').clientWidth + 1,
        ),
        width + ' overflow',
      )
    }
    assert.deepEqual(errors, [])
    console.log(
      'Kit, surface selection, two layers, silent MIDI bridge, Linux fallback and five widths passed',
    )
  } finally {
    if (errors.length) console.error(errors)
    await b.close()
  }
})()
