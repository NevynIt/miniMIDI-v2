const assert = require('node:assert/strict')
const { chromium } = require('playwright')
const fs = require('node:fs/promises')
const base = process.env.DESIGNER_ORIGIN || 'http://127.0.0.1:8115'
const popup = async (p, id) => (await Promise.all([p.waitForEvent('popup'), p.click(id)]))[0]
const download = async (p, id) => {
  const [file] = await Promise.all([p.waitForEvent('download'), p.click(id)])
  return fs.readFile(await file.path())
}
;(async () => {
  const b = await chromium.launch({ args: ['--no-sandbox'] })
  const errors = []
  const c = await b.newContext()
  c.setDefaultTimeout(10500)
  // Observe the existing compiler at the worker boundary. The live player,
  // isolated replay and ARM packaging must share the same source project.
  await c.addInitScript(() => {
    if (!location.pathname.endsWith('/wizard-engine.html')) return
    const projects = new Map()
    const send = Worker.prototype.postMessage
    window.compilations = []
    Worker.prototype.postMessage = function (message, ...args) {
      const { project, target } = message || {}
      if (project?.root === 'rack' && target) {
        if (!projects.has(project)) projects.set(project, projects.size)
        window.compilations.push([projects.get(project), target])
      }
      return send.call(this, message, ...args)
    }
  })
  c.on('page', (p) => p.on('pageerror', (e) => errors.push(String(e))))
  const home = await c.newPage()
  let p
  try {
    await home.goto(base + '/')
    p = await popup(home, 'a[href="./hardware-design/wizard.html"]')
    const next = () => p.click('#next')
    const goal = (key) => p.click('[data-goal="' + key + '"]')
    const pick = (key) => p.click('[data-module="' + key + '"]')
    const board = (key) => p.click('[data-board="' + key + '"]')
    const restart = async () => {
      await p.click('#restart')
      await p.waitForSelector('#goals:visible')
    }
    const size = async () => {
      for (const width of [320, 390, 768, 1280]) {
        await p.setViewportSize({ width, height: 844 })
        assert(
          await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth),
          'overflow at ' + width,
        )
      }
    }
    await p.waitForSelector('#uses button')
    assert.equal(await p.locator('.brand').getAttribute('href'), '/minimidi')
    await size()
    await goal('seq')
    await next()
    await p.waitForSelector('#edit:enabled')
    await size()
    assert.match(await p.innerText('#shopping'), /Pico 2.*\n\$5\.00/)
    // Ask the hosted engine for each advertised module. No second catalogue in the wizard.
    const counts = await p.evaluate(
      async (bytes) => {
        const frame = document.createElement('iframe')
        frame.hidden = true
        frame.src = document.querySelector('iframe').src
        const origin = new URL(frame.src).origin
        const hardware = new Blob([bytes])
        let id = 0
        function request(send) {
          return new Promise((resolve, reject) => {
            const timeout = setTimeout(() => reject(Error('No engine reply')), 15000)
            function receive(e) {
              if (
                e.source !== frame.contentWindow ||
                e.origin !== origin ||
                e.data?.kind !== 'wizard-result' ||
                e.data.id !== id
              )
                return
              clearTimeout(timeout)
              window.removeEventListener('message', receive)
              if (e.data.error) reject(Error(e.data.error))
              else resolve(e.data.result)
            }
            window.addEventListener('message', receive)
            send()
          })
        }
        const catalogue = await request(() => document.body.append(frame))
        const counts = {}
        for (const [group, entries] of Object.entries(catalogue)) {
          counts[group] = entries.length
          for (const entry of entries) {
            const selection = {
              surfaces: [],
              sounds: ['sound.piano'],
              effects: [],
              midi: [],
              sequence: false,
              tempo: 120,
              bridge: false,
              [group]: [entry.key],
            }
            const data = { selection, hardware }
            const plan = await request(() =>
              frame.contentWindow.postMessage(
                { kind: 'wizard-command', action: 'plan', id: ++id, data },
                origin,
              ),
            )
            if (!plan.canBuild) throw Error(entry.key + ' ' + plan.reasons.join(', '))
          }
        }
        frame.remove()
        return counts
      },
      (await download(p, '#hardwareYaml')).toString(),
    )
    console.log('Individual Pico 2 plans', counts)
    const hd = await popup(p, '#edit')
    await hd.waitForSelector('#return-to-wizard')
    await hd.click('a[href="#diagram"]')
    await hd.fill('#name', 'Test Piano')
    await hd.locator('#name').blur()
    await hd.click('#return-to-wizard')
    await p.waitForSelector('#edits:has-text("edits applied")')
    assert.match(await p.innerText('#shopping'), /Test Piano/)
    await hd.close()
    await next()
    await pick('apcMk2')
    await pick('p85')
    await pick('microFreak')
    await p.click('.midiEditor summary')
    const knobs = p.locator('.midiEditor details select')
    await knobs.nth(0).selectOption('23')
    await knobs.nth(2).selectOption('sound.piano|level')
    await p.fill('#musical input[type=number]', '112')
    await p.fill('#musical input[type=search]', 'flute')
    await pick('sound.flute')
    await pick('room')
    await size()
    await next()
    await p.click('#listen')
    await p.waitForSelector('#again:visible', { timeout: 110000 })
    await p.click('#keys button')
    await p.waitForSelector('#listen:enabled')
    assert.match(await p.innerText('#result'), /Audio peak/)
    await size()
    const project = (await download(p, '#project')).toString()
    for (const s of [
      'Test Piano',
      'sound.piano',
      'sound.flute',
      'room',
      'apcMk2',
      'p85',
      'sequencer',
      'tempo: 112',
    ])
      assert(project.includes(s), s)
    const fw = await popup(p, '#openFW')
    await fw.waitForSelector('.fw-top:has-text("Test Piano")')
    const saved = (await download(fw, '[data-fw=save]')).toString()
    for (const s of [
      'Test Piano',
      'sound.flute',
      'room',
      'apcMk2',
      'p85',
      'microFreak',
      'cc: 23',
      'in: level',
      'tempo: 112',
    ])
      assert(saved.includes(s), s)
    await fw.close()
    await p.click('#compileRack')
    await p.waitForSelector('#uf2:visible', { timeout: 145000 })
    const frame = p.frames().find((f) => f.url().includes('wizard-engine.html'))
    await p.waitForSelector('#stage:visible')
    assert.deepEqual(await frame.evaluate(() => window.compilations), [
      [0, 'wasm32'],
      [0, 'rp2350'],
    ])
    const uf2 = await download(p, '#uf2')
    assert(uf2.length > 64000 && uf2.length % 512 === 0)
    assert.equal(uf2.readUInt32LE(0), 0x0a324655)
    assert.equal(uf2.readUInt32LE(uf2.length - 484), 0xe48bff59)
    console.log('Pico 2, both designers, project, WebAssembly and UF2', uf2.length)
    await p.click('#back')
    await pick('room')
    assert(await p.isHidden('#uf2'))
    await restart()
    await goal('synth')
    await goal('bridge')
    await next()
    await board('picoUsb')
    await next()
    await next()
    await p.click('#listen')
    await p.waitForSelector('#keys:visible', { timeout: 105000 })
    await p.click('#keys button:nth-child(3)')
    await p.waitForSelector('#listen:enabled')
    assert.match(await p.innerText('#result'), /First MIDI block · E3/)
    console.log('MIDI only, individual note')
    await restart()
    await p.click('#more summary')
    await goal('stick')
    await next()
    await p.waitForSelector('#edit:enabled')
    assert.match(await p.innerText('#shopping'), /13\.99/)
    assert.match(await p.innerText('#estimate'), /23\.98/)
    await next()
    await next()
    await p.waitForSelector('#project:enabled')
    assert(await p.isDisabled('#compileRack'))
    assert.match((await download(p, '#project')).toString(), /GP43/)
    await restart()
    await next()
    await board('pico')
    await next()
    await pick('launchpad')
    await next()
    await p.click('#compileRack')
    await p.waitForSelector('#uf2:visible', { timeout: 145000 })
    const pico = await download(p, '#uf2')
    assert.equal(pico.readUInt32LE(pico.length - 484), 0xe48bff56)
    console.log('Pico, Launchpad and UF2', pico.length)
    await p.goto(base + '/hardware-design/?build=bank')
    await p.click('#wizard')
    await p.waitForSelector('#edit:enabled')
    assert.match(await p.innerText('#shopping'), /10 CPU/)
    await next()
    await next()
    await p.waitForSelector('#project:enabled')
    assert(await p.isDisabled('#compileRack'))
    await p.click('#back')
    await p.click('#back')
    await p.selectOption('#quantity', '3')
    await p.waitForSelector('#edit:enabled')
    assert.match(await p.innerText('#shopping'), /Zero-M[\s\S]*3 CPU/)
    await p.goto(base + '/hardware-design/?build=tdm')
    await p.click('#wizard')
    await p.waitForSelector('#edit:enabled')
    assert.match(await p.innerText('#shopping'), /Wired R9/)
    await p.goto(base + '/hardware-design/wizard.html?items=esp-1&goals=synth')
    await next()
    await next()
    await p.waitForSelector('#rack:enabled')
    assert(await p.isDisabled('#project'))
    assert(await p.isDisabled('#compileRack'))
    assert.match(await p.innerText('#projectNote'), /reference budget/)
    await p.click('#listen')
    await p.waitForSelector('#again:visible', { timeout: 110000 })
    const ref = await popup(p, '#openFW')
    await ref.waitForSelector('[data-fw=save]')
    const reference = (await download(ref, '[data-fw=save]')).toString()
    assert.match(reference, /Guided Piano/)
    assert.doesNotMatch(reference, /ESP32-S3/)
    await ref.close()
    console.log('Kit, bank and ESP limits, R9 handoff, four responsive widths')
    assert.deepEqual(errors, [])
  } catch (e) {
    if (p && !p.isClosed())
      console.log((await p.innerText('body').catch(() => String(e))).slice(-800), errors)
    throw e
  } finally {
    await b.close()
  }
})().catch((e) => {
  console.error(e)
  process.exitCode = 1
})
