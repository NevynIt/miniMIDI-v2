// Start at Goals with no saved links. No Web Serial or MIDI permissions.
const { chromium } = require('playwright')
const assert = require('node:assert/strict')
const fs = require('node:fs/promises')
const direct = !!process.env.PIANO_OUT
const bridge = !process.env.NO_BRIDGE
const base = process.env.DESIGNER_ORIGIN || 'http://127.0.0.1:8115'
;(async () => {
  const b = await chromium.launch({ args: ['--disable-audio-output', '--no-sandbox'] })
  const errors = []
  const c = await b.newContext({ viewport: { width: 1045, height: 1134 } })
  c.on('page', (p) => p.on('pageerror', (e) => errors.push(e.message)))
  const p = await c.newPage()
  const download = async (page, button) => {
    const [file] = await Promise.all([page.waitForEvent('download'), page.click(button)])
    return fs.readFile(await file.path())
  }
  try {
    p.setDefaultTimeout(15000)
    await p.goto(base + '/hardware-design/wizard.html')
    for (const key of ['bridge', 'seq', 'monitor', 'host', 'pc', 'usb'])
      if (key !== 'bridge' || bridge) await p.click('[data-goal="' + key + '"]')
    await p.click('#next')
    await p.waitForSelector('#edit:enabled')
    const checkNavigation = async () => {
      for (const [width, height] of [
        [1045, 960],
        [390, 844],
      ]) {
        await p.setViewportSize({ width, height })
        const clear = await p.evaluate(() => {
          const content = document.querySelector('.pane > section:not([hidden])')
          return (
            document.querySelector('.bottom').getBoundingClientRect().top >=
            content.getBoundingClientRect().bottom
          )
        })
        assert(clear, 'Navigation obscures ' + width + ' px layout')
      }
      await p.setViewportSize({ width: 1045, height: 960 })
    }
    await checkNavigation()
    const board = p.locator('#suggestions button').first()
    assert.equal(await board.getAttribute('data-board'), 'usbC')
    assert.equal(await board.getAttribute('aria-pressed'), 'true')
    assert.match(await board.innerText(), /Performance UF2/)
    if (bridge) assert.match(await p.innerText('[data-board=usbA]'), /Plan & simulate/)
    assert.doesNotMatch(
      await p.textContent('#shopping'),
      /Power only|No board-specific UF2|No computer data|PIO host/,
    )
    const { load } = await import('../../../configurator/web/vendor/js-yaml.mjs')
    const hw = load((await download(p, '#hardwareYaml')).toString())
    assert.equal(hw.extensions.bench, undefined)
    assert.equal(hw.extensions.boardGuide.requested.length, bridge ? 7 : 6)
    const port = (id) => hw.components.find((c) => c.profile === id).usb
    assert.equal(port('usbHost').controller, 'native')
    assert.equal(port('usbHost').connector, 'USB-C 6')
    assert.equal(port('usbDevice').controller, 'pio')
    assert.equal(port('usbDevice').connector, 'USB-C 9')
    assert.deepEqual(port('usbDevice').pins, { dp: 'GP12', dm: 'GP13' })
    console.log('Goals → WS34641 hardware YAML with native host and PIO device passed')
    await p.click('#next')
    await p.waitForSelector('[data-module="mpkMini3"]')
    await checkNavigation()
    const pick = async (key) => {
      const button = p.locator('[data-module="' + key + '"]')
      if (key.startsWith('sound.')) await button.evaluate((el) => (el.closest('details').open = true))
      await button.click()
    }
    const surfaces = direct
      ? ['apcMk2', 'mpkMini3', 'circuitTracks']
      : ['apcMk2', 'mpkMini3', 'launchpad', 'circuitTracks']
    for (const key of surfaces) await pick(key)
    const sounds = direct
      ? 'fm-bell chime drone koto halo organ flute choir round kalimba brass violin horn viola kit kick snare hat conga'
      : 'fm-bell chime gong drone koto halo kit kalimba organ flute choir'
    for (const key of sounds.split(' ')) await pick('sound.' + key)
    const effects = direct ? ['drive', 'echo', 'room'] : ['room', 'echo', 'drive', 'filter', 'arp']
    for (const key of effects) await pick(key)
    await p.fill('#musical input[min="30"]', '108')
    await p.locator('#mpkKit').evaluate((el) => el.closest('details')?.setAttribute('open', ''))
    await p.check('#mpkKit')
    assert.equal(await p.inputValue('#registerCount'), '2')
    const notices = await p.innerText('#musicChecks')
    if (bridge) assert.match(notices, /MIDI monitor output to the PC/)
    if (direct) {
      assert.match(notices, /19 sound choices · 2 simultaneous registers/)
      assert.match(notices, /MIDI filter passes notes 36–96/)
      assert.doesNotMatch(notices, /simulation only/)
    } else {
      assert.match(notices, /11 sound choices · 2 simultaneous registers/)
      assert.match(notices, /Launchpad grid · simulation only/)
      assert.doesNotMatch(notices, /MIDI filter passes/)
    }
    await checkNavigation()
    await p.click('#next')
    await p.waitForSelector('#compileRack:enabled', { timeout: 100000 })
    assert.equal(await p.textContent('#compileRack'), 'Build performance firmware')
    const saved = await download(p, '#project')
    const project = load(saved.toString())
    assert.deepEqual(load(project.hardware), hw)
    assert.equal(project.plan.settings.tracks.length, direct ? 13 : 14)
    assert.equal(project.plan.rack.nodes.length, 14 + Number(!direct) + Number(bridge))
    await p.click('#compileRack')
    await p.waitForSelector('#uf2:visible', { timeout: 100000 })
    assert.match(await p.innerText('#built'), /Linked SRAM.*B free/)
    const mode = !bridge ? /USB MIDI bridge off/ : direct ? /direct rack events/ : /processed notes/
    assert.match(await p.innerText('#built'), mode)
    const uf2 = await download(p, '#uf2')
    const [f] = await Promise.all([p.waitForEvent('popup'), p.click('#openFW')])
    await f.waitForSelector('.fw-top:has-text("WS34641")')
    await f.click('[data-fw=build]')
    await f.waitForSelector('[data-fw=host]', { timeout: 100000 })
    assert(uf2.equals(await download(f, '[data-fw=host]')))
    if (direct) {
      await fs.writeFile(process.env.PIANO_OUT + '.yaml', saved)
      await fs.writeFile(process.env.PIANO_OUT + '.uf2', uf2)
    }
    if (process.argv[2]) assert(uf2.equals(await fs.readFile(process.argv[2])))
    console.log('Full rack UF2 matches Firmware Designer', uf2.length)
    assert.deepEqual(errors, [])
  } catch (e) {
    console.error((await p.innerText('body')).slice(-1600))
    throw e
  } finally {
    await b.close()
  }
})()
