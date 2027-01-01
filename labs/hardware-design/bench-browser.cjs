const assert = require('node:assert/strict')
const { chromium } = require('playwright')
const fs = require('node:fs/promises')
const base = (process.env.DESIGNER_ORIGIN || 'http://127.0.0.1:8115') + '/hardware-design/'
const out = process.env.BENCH_OUT
const download = async (p, id) => {
  const [f] = await Promise.all([p.waitForEvent('download'), p.click(id)])
  return fs.readFile(await f.path(), 'utf8')
}
;(async () => {
  const { builds } = await import('../../configurator/web/hardware-design/bench.mjs')
  const { estimate } = await import('../../configurator/web/hardware-design/build-cost.mjs')
  const b = await chromium.launch({ args: ['--no-sandbox'] })
  const errors = []
  const c = await b.newContext()
  c.setDefaultTimeout(7500)
  c.on('page', (p) => p.on('pageerror', (e) => errors.push(String(e))))
  let p = await c.newPage()
  try {
    await p.goto(base + 'bench.html?collection=new')
    await p.waitForSelector('#review')
    await p.reload()
    await p.waitForSelector('#review')
    assert.equal(await p.locator('#list button').count(), 20)
    await p.click('#filters button:has-text("Clear")')
    await p.waitForSelector('#review')
    assert.equal(await p.getAttribute('.brand', 'href'), '/minimidi')
    assert.equal(await p.locator('#list button').count(), 50)
    for (const [group, count] of [
      ['mcu', 42],
      ['linux', 8],
      ['new', 20],
      ['original', 30],
      ['', 50],
    ]) {
      await p.selectOption('#collection', group)
      assert.equal(await p.locator('#list button').count(), count)
    }
    await p.click('#families button:has-text("RP2040-PiZero")')
    assert.equal(await p.locator('#list button').count(), 4)
    await p.click('#filters button:has-text("LCD HAT")')
    assert.equal(await p.locator('#list button').count(), 0)
    await p.click('#filters button:has-text("Clear")')
    await p.click('#filters button:has-text("TDM")')
    assert.equal(await p.locator('#list button').count(), 4)
    await p.click('#filters button:has-text("Mic")')
    assert.equal(await p.locator('#list button').count(), 1)
    await p.waitForSelector('#detail input')
    await p.check('#detail input')
    assert.match(await p.innerText('#detail summary'), /1 \/ 33/)
    await p.click('#filters button:has-text("Clear")')
    for (const width of [320, 390, 768, 1280]) {
      await p.setViewportSize({ width, height: 840 })
      assert(
        await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth),
        'overflow at ' + width,
      )
    }
    await p.setViewportSize({ width: 390, height: 844 })
    await p.selectOption('#jump', '07')
    await p.check('#sides')
    await p.waitForSelector('#review')
    assert.match(await p.innerText('#detail h2'), /Pocket arpeggiator/)
    for (const [name, selector] of [
      ['cover art', '.scene'],
      ['components', 'svg'],
    ]) {
      await p.click('.pictures button[aria-label*="' + name + '"]')
      await p.waitForSelector('#picture-dialog[open] ' + selector)
      await p.click('#picture-dialog button')
    }
    await p.uncheck('#sides')
    await p.setViewportSize({ width: 1280, height: 840 })
    await p.click('#starters [data-build="02"]')
    const [hd] = await Promise.all([p.waitForEvent('popup'), p.click('#review')])
    await hd.waitForSelector('#pin-audit:visible')
    assert.match(await hd.innerText('#pin-audit'), /GP12/)
    await hd.close()
    for (const build of builds) {
      const n = build.number
      await p.close()
      p = await c.newPage()
      await p.goto(base + 'bench.html?build=' + n)
      await p.waitForSelector('#review')
      assert.equal(await p.locator('.pictures svg').count(), 1)
      assert.equal(await p.locator('.part-prices li svg').count(), estimate(build).lines.length)
      assert.equal(await p.locator('.part-prices li').count(), estimate(build).lines.length)
      assert(
        (await p.locator('.pictures .scene').evaluate((el) => el.style.backgroundImage)).includes(
          'music-' + Math.ceil(Number(n) / 9) + '.webp',
        ),
      )
      if (['37', '46', '50'].includes(n)) {
        const [editor] = await Promise.all([p.waitForEvent('popup'), p.click('#review')])
        await editor.waitForSelector('#pin-audit[open]')
        const pins = await editor.innerText('#pin-audit')
        assert(pins.includes({ 37: 'GP14', 46: 'BCM21', 50: 'GP43' }[n]))
        await editor.close()
      }
      const yaml = await download(p, '#detail button:has-text("Hardware YAML")')
      await p.click('#detail a')
      await p.waitForSelector('#edit:enabled')
      assert((await p.innerText('#shopping')).includes(build.name))
      assert.equal(await download(p, '#hardwareYaml'), yaml)
      await p.click('#next')
      await p.click('#next')
      await p.waitForSelector('#rack:enabled')
      assert.equal(await p.isDisabled('#project'), build.linux)
      if (build.linux) assert.match(await p.innerText('#projectNote'), /reference budget/)
      if (build.fit.includes('hat'))
        assert.doesNotMatch(await p.innerText('#checks'), /expects a matching panel/)
      assert(await p.isDisabled('#compileRack'))
      if (await p.isDisabled('#listen')) throw Error(n + ' ' + (await p.innerText('#checks')))
      const project = build.linux ? null : await download(p, '#project')
      const rack = await download(p, '#rack')
      if (project) assert(project.includes(build.name))
      if (out) {
        await fs.mkdir(out + '/' + n, { recursive: true })
        if (project) await fs.writeFile(out + '/' + n + '/firmware.yaml', project)
        await fs.writeFile(out + '/' + n + '/rack.yaml', rack)
      }
      if (['01', '02', '30', '33', '37', '41', '46', '49', '50'].includes(n)) {
        await p.click('#listen')
        await p.waitForSelector('#keys:visible', { timeout: 110000 })
        console.log(n, await p.innerText('#result'))
        if (build.goals.includes('synth')) assert.match(await p.innerText('#result'), /Audio peak/)
      }
      if (n === '46') {
        const [fw] = await Promise.all([p.waitForEvent('popup'), p.click('#openFW')])
        const saved = await download(fw, '[data-fw=save]')
        assert.match(saved, /apcMk2/)
        assert.doesNotMatch(saved, /bench_linux/)
        await fw.close()
      }
      if (n === '30') {
        const [fw] = await Promise.all([p.waitForEvent('popup'), p.click('#openFW')])
        await fw.waitForSelector('.fw-top:has-text("Stereo effects lab")')
        const saved = await download(fw, '[data-fw=save]')
        for (const token of [
          'bench_weact',
          'bench_charlie',
          'GP22',
          'GP21',
          'GP36',
          'sound.flute',
          'room',
        ])
          assert(saved.includes(token), token)
        await fw.close()
      }
      console.log(n, build.name)
    }
    assert.deepEqual(errors, [])
  } catch (e) {
    console.log((await p.innerText('body')).slice(-700), errors)
    throw e
  } finally {
    await b.close()
  }
})().catch((e) => {
  console.error(e)
  process.exitCode = 1
})
