// Start at Goals with no saved links. No Web Serial or MIDI permissions.
const { chromium } = require('playwright')
const assert = require('node:assert/strict')
const fs = require('node:fs/promises')
const direct = !!process.env.PIANO_OUT
const zero = !!process.env.PIZERO
const bridge = !process.env.NO_BRIDGE
const base = process.env.DESIGNER_ORIGIN || 'http://127.0.0.1:8115'
;(async () => {
  const b = await chromium.launch({ args: ['--disable-audio-output', '--no-sandbox'] })
  const errors = []
  const c = await b.newContext({ viewport: { width: 1045, height: 1134 } })
  c.on('page', (p) => p.on('pageerror', (e) => errors.push(e.message)))
  const p = await c.newPage()
  await p.addInitScript(() => {
    window.addEventListener('message', (e) => {
      if (e.data?.result?.bin) window.group = e.data.result
    })
  })
  const download = async (page, button) => {
    const [file] = await Promise.all([page.waitForEvent('download'), page.click(button)])
    return fs.readFile(await file.path())
  }
  try {
    p.setDefaultTimeout(15000)
    await p.goto(base + '/hardware-design/wizard.html')
    for (const key of [
      'bridge',
      'seq',
      'monitor',
      'host',
      'pc',
      'usb',
      ...(zero ? ['sd', 'stream', 'expand'] : []),
    ])
      if (key !== 'bridge' || bridge)
        await p.locator('[data-goal="' + key + '"]').evaluate((el) => el.click())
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
    const board = zero ? p.locator('[data-board=pi2040]') : p.locator('#suggestions button').first()
    if (zero) await board.click()
    assert.equal(await board.getAttribute('data-board'), zero ? 'pi2040' : 'usbC')
    assert.equal(await board.getAttribute('aria-pressed'), 'true')
    assert.match(await board.innerText(), /Performance UF2/)
    if (bridge && !zero) assert.match(await p.innerText('[data-board=usbA]'), /Plan & simulate/)
    assert.doesNotMatch(
      await p.textContent('#shopping'),
      /Power only|No board-specific UF2|No computer data|native host/,
    )
    const { load } = await import('../../../configurator/web/vendor/js-yaml.mjs')
    const hw = load((await download(p, '#hardwareYaml')).toString())
    assert.equal(hw.extensions.bench, undefined)
    assert.equal(hw.extensions.boardGuide.requested.length, (bridge ? 7 : 6) + (zero ? 3 : 0))
    const port = (id) => hw.components.find((c) => c.profile === id).usb
    assert.equal(port('usbHost').controller, 'pio')
    assert.equal(port('usbHost').connector, zero ? 'USB-C' : 'USB-C 9')
    assert.equal(port('usbDevice').controller, 'native')
    assert.equal(port('usbDevice').connector, zero ? 'USB-C' : 'USB-C 6')
    assert.deepEqual(
      port('usbHost').pins,
      zero ? { dp: 'GP6', dm: 'GP7' } : { dp: 'GP12', dm: 'GP13' },
    )
    console.log('Goals → ' + hw.name + ' hardware YAML with PIO host and native device passed')
    await p.click('#next')
    await p.waitForSelector('[data-module="mpkMini3"]')
    await checkNavigation()
    const pick = async (key) => {
      const button = p.locator('[data-module="' + key + '"]')
      if (key.startsWith('sound.'))
        await button.evaluate((el) => (el.closest('details').open = true))
      await button.click()
    }
    const surfaces = direct
      ? ['apcMk2', 'mpkMini3', 'circuitTracks', ...(zero ? ['microFreak', 'midiKeys'] : [])]
      : ['apcMk2', 'mpkMini3', 'launchpad', 'circuitTracks']
    for (const key of surfaces) await pick(key)
    const sounds = direct
      ? 'fm-bell chime drone koto halo organ flute choir round kalimba brass violin horn viola kit kick snare hat conga'
      : 'fm-bell chime gong drone koto halo kit kalimba organ flute choir'
    for (const key of sounds.split(' ')) await pick('sound.' + key)
    const effects = direct ? ['drive', 'echo', 'room'] : ['room', 'echo', 'drive', 'filter', 'arp']
    for (const key of effects) await pick(key)
    assert.equal(await p.isChecked('#rackOverdub'), false)
    if (!direct) await p.check('#rackOverdub')
    await p.fill('#musical input[min="30"]', '108')
    await p.locator('#mpkKit').evaluate((el) => el.closest('details')?.setAttribute('open', ''))
    await p.check('#mpkKit')
    assert.equal(await p.inputValue('#registerCount'), '2')
    if (zero && direct) await p.selectOption('#registerCount', '3')
    const notices = await p.innerText('#musicChecks')
    if (bridge) assert.match(notices, /MIDI monitor output to the PC/)
    if (direct) {
      assert.match(
        notices,
        zero
          ? /19 sound choices · 3 simultaneous registers/
          : /19 sound choices · 2 simultaneous registers/,
      )
      assert.match(notices, /MIDI filter passes notes 36–96/)
      assert.doesNotMatch(notices, /simulation only/)
    } else {
      assert.match(notices, /Notes repeat every 4.44 seconds/)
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
    const steps = project.plan.rack.nodes.find((n) => n.module === 'sequencer')
    assert.equal(steps.values.mode, direct ? 5 : 2)
    if (direct) {
      // Render across two 32-step cycles in the actual compiled wizard rack.
      const peaks = await p.evaluate(async () => {
        const { openRack } = await import('./stage-standard.mjs')
        const rack = await openRack(group)
        const cable = group.midiInputs.find((m) => m.module === 'mpkMini3' && m.channel === 1).cable
        rack.command(0x5a000000, 1) // FM bell
        rack.command((cable << 16) | 0x903c, 110)
        const peaks = [0, 0, 0]
        for (let i = 0; i < 14000; ++i) {
          if (i === 90) rack.command((cable << 16) | 0x803c, 0)
          const block = rack.block()
          const k = i < 90 ? 0 : i < 300 ? 1 : 2
          for (const sample of new Int16Array(block.buffer, block.byteOffset, 32))
            peaks[k] = Math.max(peaks[k], Math.abs(sample))
        }
        rack.end()
        return peaks
      })
      assert(
        peaks[0] > 0 && peaks[1] > 0 && peaks[2] === 0,
        'FM bell attack, release, silence ' + peaks,
      )
      console.log('FM bell · 60 ms tap, natural release, no replay in two cycles', peaks)
    }
    assert.equal(project.plan.settings.tracks.length, direct ? (zero ? 16 : 13) : 14)
    assert.equal(
      project.plan.rack.nodes.length,
      14 + Number(!direct) + Number(bridge) + (zero && direct ? 3 : 0),
    )
    await p.click('#compileRack')
    await p.waitForSelector('#uf2:visible', { timeout: 100000 })
    if (zero) console.log(await p.innerText('#checks'))
    assert.match(await p.innerText('#built'), /Linked SRAM.*B free/)
    const mode = !bridge ? /USB MIDI bridge off/ : direct ? /direct rack events/ : /processed notes/
    if (zero) console.log(await p.innerText('#checks'))
    assert.match(await p.innerText('#built'), mode)
    const uf2 = await download(p, '#uf2')
    const [f] = await Promise.all([p.waitForEvent('popup'), p.click('#openFW')])
    await f.waitForSelector(
      zero ? '.fw-top:has-text("RP2040-PiZero")' : '.fw-top:has-text("WS34641")',
    )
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
