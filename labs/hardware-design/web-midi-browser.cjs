// Browser-only MIDI devices. No system ports or permissions are used.
const { chromium } = require('playwright')
const assert = require('node:assert/strict')
const fs = require('node:fs/promises')
const base = (process.env.DESIGNER_ORIGIN || 'http://127.0.0.1:8115') + '/hardware-design/'
;(async () => {
  const b = await chromium.launch({ args: ['--no-sandbox', '--disable-audio-output'] })
  const p = await b.newPage({ viewport: { width: 390, height: 854 } })
  p.setDefaultTimeout(13000)
  const errors = []
  p.on('pageerror', (e) => {
    errors.push(e.message)
    console.error(e.message)
  })
  await p.addInitScript(() => {
    window.accessCount = 0
    const port = (id, name) => ({
      id,
      name,
      state: 'connected',
      written: [],
      send(data) {
        this.written.push([...data])
      },
    })
    const inputs = new Map(),
      outputs = new Map()
    for (const [id, name] of Object.entries({
      k: 'APC Key 25 mk2',
      p: 'APC Key 25 mk2 MIDI 2',
      m: 'MicroFreak',
      c: 'Circuit Tracks',
      d: 'Pads',
      a: 'MPK mini mk3',
      g: 'Generic keyboard',
    }))
      inputs.set(id, port(id, name))
    outputs.set('l', port('l', 'APC Key 25 mk2 MIDI 2'))
    outputs.set('o', port('o', 'External synth'))
    window.devices = { inputs, outputs }
    Object.defineProperty(navigator, 'requestMIDIAccess', {
      value: async (options) => {
        if (options.sysex !== false) throw Error('Unexpected MIDI permissions')
        accessCount++
        return devices
      },
    })
    window.AudioContext = class extends AudioContext {
      createAnalyser() {
        return (window.scope = super.createAnalyser())
      }
    }
    window.addEventListener('message', (e) => {
      if (e.data?.kind === 'wizard-result' && e.data.result?.bin) window.group = e.data.result
    })
  })
  const click = (s) => p.click(s)
  const send = (id, ...data) =>
    p.evaluate(([id, data]) => devices.inputs.get(id).onmidimessage({ data }), [id, data])
  const open = async (n) => {
    await p.goto(base + 'wizard.html?bench=' + n + '&play=1')
    await p.waitForSelector('#stage:visible')
  }
  const seen = (id, t) =>
    p.waitForFunction(([id, t]) => document.getElementById(id).textContent.includes(t), [id, t])
  const sound = () =>
    p.waitForFunction(() => {
      const a = new Float32Array(1024)
      window.scope?.getFloatTimeDomainData(a)
      return Math.max(...a) > 0.001
    })
  try {
    await open('07')
    assert(await p.isHidden('#web-host'))
    await open('25&surfaces=microFreak,circuitTracks,pads8,midiKeys')
    assert(await p.isVisible('#web-midi'))
    await click('#back')
    for (const module of ['microFreak', 'circuitTracks', 'pads8', 'midiKeys'])
      assert.equal(await p.getAttribute('[data-module="' + module + '"]', 'aria-pressed'), 'true')
    const channel = p
      .locator('.midiEditor fieldset')
      .filter({ hasText: 'Circuit Tracks' })
      .locator('select')
      .first()
    await channel.selectOption('3')
    assert.equal(await p.locator('.midiEditor details select').count(), 0)
    await click('#next')
    await p.waitForSelector('#stage:visible')
    assert.equal(await p.evaluate(() => accessCount), 0)
    await click('#web-midi')
    assert.equal(await p.inputValue('#web-keys'), 'k')
    assert.equal(await p.inputValue('#web-panel'), 'p')
    assert.equal(await p.inputValue('#web-lights'), 'l')
    for (const [module, id] of Object.entries({
      microFreak: 'm',
      circuitTracks: 'c',
      pads8: 'd',
      midiKeys: 'g',
    }))
      await p.selectOption('[data-input="' + module + '"]', id)
    await send('p', 144, 66, 127)
    await seen('apcHint', 'Tap a step')
    await send('k', 144, 60, 101)
    await seen('notes', 'C4')
    await sound()
    await send('m', 145, 64, 96)
    await seen('notes', 'E4')
    await send('c', 144, 67, 100)
    await seen('web-traffic', 'filtered')
    assert.doesNotMatch(await p.innerText('#notes'), /G4/)
    await send('c', 146, 67, 100)
    await seen('notes', 'G4')
    await p.evaluate(() => {
      devices.inputs.set('spare', { id: 'spare', name: 'Spare', state: 'connected' })
      devices.onstatechange({ port: devices.inputs.get('spare') })
    })
    await p.waitForTimeout(100)
    assert.match(await p.innerText('#notes'), /G4/)
    await send('m', 177, 23, 91)
    await seen('web-traffic', 'CC 23')
    await send('d', 153, 36, 117)
    await seen('notes', 'C2')
    assert(await p.evaluate(() => devices.outputs.get('l').written.length > 0))
    assert(await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth))
    await p.evaluate(() => {
      devices.inputs.get('d').state = 'disconnected'
      devices.onstatechange({ port: devices.inputs.get('d') })
    })
    await seen('notes', 'Ready')
    assert.equal(await p.inputValue('[data-input=pads8]'), '')
    await send('g', 144, 58, 98)
    await sound()
    await click('#web-midi')
    assert(await p.evaluate(() => [...devices.inputs.values()].every((port) => !port.onmidimessage)))
    const [file] = await Promise.all([p.waitForEvent('download'), click('#rack')])
    const yaml = await fs.readFile(await file.path(), 'utf8')
    for (const s of [
      'module: microFreak',
      'module: circuitTracks',
      'channel: 3',
    ])
      assert(yaml.includes(s), s)
    // The actual generated C++ mix must isolate note release by cable, honor
    // the channel filter and leave unassigned CCs free. See ws34641/controls.cjs.
    const result = await p.evaluate(async () => {
      const { openRack } = await import('./stage-standard.mjs')
      const rack = await openRack(group)
      const command = (name, s, n, v) =>
        rack.command((group.midiInputs.find((x) => x.module === name).cable << 16) | (s << 8) | n, v)
      function peak() {
        let peak = 0
        for (let i = 0; i < 150; i++) {
          const data = rack.block()
          for (const n of new Int16Array(data.buffer, data.byteOffset, 32))
            peak = Math.max(peak, Math.abs(n))
        }
        return peak
      }
      command('circuitTracks', 144, 60, 120)
      const ignored = peak()
      command('microFreak', 177, 23, 0)
      command('circuitTracks', 146, 60, 120)
      const low = peak()
      command('microFreak', 177, 23, 127)
      const high = peak()
      rack.end()
      return { ignored, low, high }
    })
    assert.equal(result.ignored, 0)
    assert(result.high > 0 && result.low > 0, result)
    console.log(
      'APC keys, panel, LED output, four additional controllers, channel filtering in generated firmware',
      result,
    )
    await click('#back')
    assert.equal(await channel.inputValue(), '3')
    assert(!yaml.includes('module: cc'))
    await open('25&surfaces=mpkMini3,microFreak,circuitTracks&mpkKit=1&view=32')
    await seen('instrument', 'Kit')
    assert.deepEqual(
      await p.evaluate(() =>
        group.midiInputs
          .filter((p) => p.module === 'mpkMini3')
          .map((p) => p.channel)
          .sort((a, b) => a - b),
      ),
      [1, 10],
    )
    await click('#back')
    assert(await p.isChecked('#mpkKit'))
    if (process.env.MPK_IMAGE)
      await p
        .locator('.midiEditor fieldset')
        .filter({ hasText: 'Akai MPK' })
        .screenshot({ path: process.env.MPK_IMAGE })
    assert.equal(await p.locator('.midiEditor details select').count(), 0)
    await click('#next')
    await p.waitForSelector('#stage:visible')
    await click('#web-midi')
    assert.equal(await p.locator('[data-input=mpkMini3]').count(), 1)
    await p.selectOption('[data-input=mpkMini3]', 'a')
    await send('a', 176, 1, 115)
    await send('a', 144, 64, 100)
    await seen('notes', 'E4')
    await sound()
    await send('a', 128, 64, 0)
    await send('a', 153, 36, 110)
    await seen('notes', 'C2')
    await sound()
    await send('a', 137, 36, 0)
    const [mpk] = await Promise.all([p.waitForEvent('download'), click('#rack')])
    const data = await fs.readFile(await mpk.path(), 'utf8')
    for (const entry of ['MPK keys', 'MPK pads', 'channel: 10', 'module: sound.kit'])
      assert(data.includes(entry), entry)
    console.log('MPK mini mk3 single input, two channel routes, Kit without implicit CC mappings passed')
    await open('26')
    await click('#web-midi')
    await p.selectOption('[data-input=midiIn]', 'g')
    await send('g', 144, 62, 99)
    await seen('notes', 'D4')
    await send('g', 128, 62, 0)
    await seen('notes', 'Ready')
    await click('#back')
    for (const id of ['microFreak', 'pads8']) await click('[data-module="' + id + '"]')
    await click('#next')
    await p.waitForSelector('#stage:visible')
    await click('#web-midi')
    await p.selectOption('[data-input=microFreak]', 'm')
    await p.selectOption('[data-input=pads8]', 'd')
    await p.selectOption('#web-notes', 'o')
    await send('m', 144, 60, 95)
    await p.waitForFunction(() =>
      devices.outputs.get('o').written.some((m) => m[0] === 144 && m[1] === 60 && m[2] === 95),
    )
    await send('d', 144, 60, 99)
    await send('m', 128, 60, 0)
    await p.waitForTimeout(120)
    assert(
      !(await p.evaluate(() =>
        devices.outputs.get('o').written.some((m) => m[0] === 128 && m[1] === 60),
      )),
    )
    await send('d', 128, 60, 0)
    await p.waitForFunction(() =>
      devices.outputs.get('o').written.some((m) => m[0] === 128 && m[1] === 60),
    )
    await click('#back')
    assert(await p.evaluate(() => [...devices.inputs.values()].every((port) => !port.onmidimessage)))
    assert.deepEqual(errors, [])
    console.log('Shared-pitch release by port, bridge note output and clean disconnect passed')
  } catch (e) {
    console.error((await p.innerText('body')).slice(-1600))
    throw e
  } finally {
    await b.close()
  }
})()
