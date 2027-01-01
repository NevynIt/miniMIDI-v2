// Exercise the hosted compiler, APC views and the generated MM2 command path.
// No Web Serial or Web MIDI access.
const assert = require('node:assert/strict')
const { chromium } = require('playwright')
const fs = require('node:fs/promises')
const base = (process.env.DESIGNER_ORIGIN || 'http://127.0.0.1:8115') + '/hardware-design/'
const full =
  'wizard.html?bench=33&surfaces=mpkMini3,launchpad,circuitTracks&mpkKit=1&sounds=sound.piano,sound.fm-bell,sound.chime,sound.gong,sound.drone,sound.koto,sound.halo,sound.kit,sound.kalimba,sound.organ,sound.flute,sound.choir&effects=room,echo,drive&midi=arp&goals=seq,bridge&tempo=108&play=1&view=a'
;(async () => {
  const b = await chromium.launch({ args: ['--disable-audio-output', '--no-sandbox'] })
  const errors = []
  const p = await b.newPage({ viewport: { width: 1440, height: 1000 } })
  p.setDefaultTimeout(20000)
  p.on('pageerror', (e) => errors.push(String(e)))
  await p.addInitScript(() => {
    window.builds = 0
    window.addEventListener('message', (e) => {
      if (e.data?.result?.bin) {
        window.group = e.data.result
        window.builds++
      }
    })
  })
  const wait = (t) =>
    p.waitForFunction((t) => document.querySelector('#instrument').textContent === t, t)
  const pad = (n) => p.locator('#apc .pad').nth(n)
  const tap = async (n) => pad(n).click()
  const fx = (t) =>
    p.waitForFunction((t) => document.querySelector('#registers output').textContent.includes(t), t)
  const screenshot = async (page, name) => {
    if (process.env.REGISTER_OUT)
      await page.screenshot({ path: process.env.REGISTER_OUT + '/' + name + '.png' })
  }
  try {
    await p.goto(base + full.replace('&play=1',''))
    await p.click('#next')
    await p.waitForSelector('#mpkKit',{state:'attached'})
    assert(await p.isChecked('#mpkKit'))
    await p.click('#next')
    await wait('Piano · Kit on pads')
    assert.equal(await p.locator('[data-action=sound]').count(), 11)
    assert.equal(await pad(18).getAttribute('aria-label'), 'Choir')
    await tap(9)
    await wait('FM bell · Kit on pads')
    await tap(29)
    await tap(17)
    await wait('FM bell + Flute · Kit on pads')
    await tap(11)
    await fx('Full')
    await wait('FM bell + Flute · Kit on pads')
    await tap(9)
    await wait('Flute · Kit on pads')
    await p.locator('#apcTabs button').nth(1).click()
    await tap(38)
    await tap(8)
    await wait('Piano + Flute · Kit on pads')
    await tap(37)
    await tap(8)
    await fx('Dry')
    await tap(8)
    await fx('Room')
    await p.locator('#apcTabs button').first().click()
    await p.locator('#apcTabs').evaluate((el) => el.scrollIntoView({ block: 'start' }))
    await screenshot(p, 'Registers-APC')
    await p.click('#panic')
    await wait('Piano + Flute · Kit on pads')
    const [file] = await Promise.all([p.waitForEvent('download'), p.click('#project')])
    const yaml = await fs.readFile(await file.path(), 'utf8')
    const { load } = await import('../../configurator/web/vendor/js-yaml.mjs')
    const rack = load(yaml).plan.rack
    const generators = rack.nodes.filter((n) => n.module.startsWith('sound.'))
    assert.equal(rack.nodes.find((n) => n.module === 'sequencer').values.tempo, 108)
    assert.equal(generators.length, 3)
    assert.deepEqual(
      generators.map((n) => [n.on, n.choices.length]),
      [
        [true, 11],
        [false, 11],
        [true, 1],
      ],
    )
    assert.equal(rack.pages.filter((page) => page.name.startsWith('Register')).length, 2)
    assert(
      yaml.includes('module: sequencer') &&
        yaml.includes('module: arp') &&
        yaml.includes('module: midiOut'),
    )
    if (process.env.REGISTER_OUT)
      await file.saveAs(process.env.REGISTER_OUT + '/miniMIDI-Registers.yaml')
    assert.equal(await p.textContent('#compileRack'), 'Build performance firmware')
    await p.click('#compileRack')
    await p.waitForSelector('#uf2:visible', { timeout: 100000 })
    const [direct] = await Promise.all([p.waitForEvent('download'), p.click('#uf2')])
    const [f] = await Promise.all([p.waitForEvent('popup'), p.click('#openFW')])
    await f.waitForSelector('.fw-top:has-text("APC without")')
    await f.click('[data-fw=build]')
    await f.waitForSelector('[data-fw=host]', { timeout: 100000 })
    const size = (await f.innerText('body')).match(/Linked group · [\d,]+ B/)?.[0]
    assert(size)
    const [planner] = await Promise.all([f.waitForEvent('download'), f.click('[data-fw=host]')])
    const uf2 = await fs.readFile(await direct.path())
    assert(uf2.equals(await fs.readFile(await planner.path())))
    console.log('Wizard and planner UF2 match', uf2.length)
    if (process.env.REGISTER_OUT) await direct.saveAs(process.env.REGISTER_OUT + '/Wizard.uf2')
    await f.locator('#plannerGraph').click()
    await f.waitForTimeout(500)
    await screenshot(f, 'Registers-graph')
    await f.close()
    assert.equal(await p.evaluate(() => builds), 1)
    console.log('11 melodic programs, 2 registers, MPK Kit, A/B LEDs and control limits, RP2350', size)
    await p.goto(
      base +
        'wizard.html?bench=33&sounds=sound.piano,sound.flute,sound.organ&effects=drive,room&play=1&view=a',
    )
    await wait('Piano')
    const [remote] = await Promise.all([p.context().waitForEvent('page'), p.click('[data-model=apc]')])
    await remote.waitForFunction(() =>
      document.querySelector('#connection')?.textContent.includes('Connected'),
    )
    await remote.locator('#apc .pad').nth(9).click()
    await wait('Flute')
    await tap(32)
    await fx('Drive')
    await tap(33)
    await fx('registers · Room')
    await tap(39)
    await tap(32)
    await fx('Drive → Room')
    await p.click('#registers button:text-is("Layer")')
    await p.click('#registers button:text-is("Organ")')
    await wait('Flute + Organ')
    await remote.close()
    await p.locator('#test h1').evaluate((el) => el.scrollIntoView({ block: 'start' }))
    await screenshot(p, 'Registers-Play')
    const peaks = await p.evaluate(async () => {
      const { openRack } = await import('./stage-standard.mjs')
      const rack = await openRack(group)
      const render = (...choices) => {
        rack.reset()
        for (const [code, value] of choices) rack.command(code, value)
        rack.command(24, 104)
        let peak = 0,
          sum = 0
        for (let i = 0; i < 220; i++) {
          const frame = rack.block()
          for (const n of new Int16Array(frame.buffer, frame.byteOffset, 32)) {
            peak = Math.max(peak, Math.abs(n))
            sum = (Math.imul(sum, 31) + n) | 0
          }
        }
        return [peak, sum]
      }
      const flute = [0x5a000000, 1],
        layer = [0x5a020000, 1],
        drive = [0x5a010000, 0],
        room = [0x5a010000, 1],
        chain = [0x5a060000, 1]
      const audio = [
        render(),
        render(flute),
        render(layer, flute),
        render(drive),
        render(room),
        render(chain, drive, room),
      ]
      const silent = render(layer, [0x5a000000, 0])
      rack.end()
      return { audio, silent }
    })
    assert.equal(peaks.silent[0], 0)
    assert(peaks.audio.every(([peak]) => peak > 0))
    assert.equal(new Set(peaks.audio.map((x) => x[1])).size, 6)
    console.log(
      'Distinct C++ outputs for Piano, Flute, both, Drive, Room and chained FX',
      peaks.audio.map((x) => x[0]),
    )
    await p.click('#back')
    await p.selectOption('#registerCount', '1')
    await p.click('#next')
    await p.waitForSelector('#registers:visible')
    assert.equal(await p.locator('[data-action=layer]').count(), 1)
    assert.equal(await p.evaluate(() => group.bank.count), 1)
    for (const width of [320, 390, 800]) {
      await p.setViewportSize({ width, height: 800 })
      assert(
        await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth),
        'layout ' + width,
      )
    }
    console.log('One-register limit and three responsive widths passed')
    assert.deepEqual(errors, [])
  } catch (e) {
    console.error(errors, (await p.innerText('body')).slice(0, 840))
    throw e
  } finally {
    await b.close()
  }
})()
