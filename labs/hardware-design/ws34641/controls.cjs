// Open the PiZero project from the full wizard replay. No board access.
const { chromium } = require('playwright')
const path = require('node:path')
const folder = process.argv[2]
const fs = require('node:fs/promises')
const assert = require('node:assert/strict')
;(async () => {
  const b = await chromium.launch({ args: ['--disable-audio-output', '--no-sandbox'] })
  const f = await b.newPage()
  f.on('pageerror', (e) => console.error(e))
  f.setDefaultTimeout(7500)
  const open = async (file) => {
    await f.goto('http://127.0.0.1:8103/standard/planner.html?plan=build')
    await f.setInputFiles('#fwOpen', file)
    await f.waitForSelector('.fw-top:has-text("RP2040-PiZero")')
  }
  const save = async (sel, out) => {
    const [file] = await Promise.all([f.waitForEvent('download'), f.click(sel)])
    await file.saveAs(out)
    return fs.readFile(out)
  }
  try {
    const fresh = await fs.readFile(path.join(folder, 'Three.yaml'), 'utf8')
    const old = fresh
      .replace('kib: 28', 'kib: 128')
      .replace('moduleKiB: 44', 'moduleKiB: 64')
      .replace('unitKiB: 1', 'unitKiB: 2')
      .replace('mhz: 144', 'mhz: 125')
    await open({ name: 'Stock.yaml', mimeType: 'application/yaml', buffer: Buffer.from(old) })
    const migrated = await save('[data-fw=save]', path.join(folder, 'Migrated.yaml'))
    for (const s of [
      'kib: 28',
      'moduleKiB: 44',
      'unitKiB: 1',
      'mhz: 144',
      'MPK pads',
      'Register 3',
    ])
      assert(migrated.includes(s), s)
    await f.reload()
    await open(path.join(folder, 'Three.yaml'))
    await f.click('#fwMappings summary')
    const options = async (id) =>
      f.locator('#fwCC' + id + ' option').evaluateAll((l) => l.map((o) => [o.value, o.textContent]))
    const ins = await options('Source'),
      dest = await options('Dest')

    for (const [name, cc, pattern] of [
      ['MPK keys', 1, /Register 1.*program/],
      ['MPK keys', 2, /Register 2.*program/],
      ['MPK keys', 3, /Drive.*on \/ off/],
      ['Circuit Tracks', 1, /Room.*on \/ off/],
      ['MicroFreak', 23, /Register 3.*level/],
    ]) {
      const val = ins.find(([, s]) => s.includes(name))[0]
      const to = dest.find(([, s]) => pattern.test(s))[0]
      await f.selectOption('#fwCCSource', val)
      await f.selectOption('#fwCCChannel', '1')
      await f.fill('#fwCCNumber', String(cc))
      await f.selectOption('#fwCCDest', to)
      await f.click('[data-fw=addCC]')
    }
    const yaml = await save('[data-fw=save]', path.join(folder, 'Mapped.yaml'))
    assert.equal(yaml.toString().match(/midiSource:/g)?.length, 5)
    await f.locator('[data-fw^="dropCC:"]').first().click()
    assert.match(await f.innerText('#fwMappings summary'), /4/)
    await f.reload()
    await open(path.join(folder, 'Mapped.yaml'))
    assert.match(await f.innerText('#fwMappings summary'), /5/)
    await f.click('[data-fw=build]')
    await f.waitForSelector('[data-fw=host]', { timeout: 25000 })
    const uf = await save('[data-fw=host]', path.join(folder, 'Mapped.uf2'))
    console.log('saved', uf.length)
  } catch (e) {
    console.error(e)
    console.error((await f.innerText('body')).slice(-2100))
    process.exitCode = 1
  } finally {
    await b.close()
  }
})()
