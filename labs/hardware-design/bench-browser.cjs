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
  const b = await chromium.launch({ args: ['--no-sandbox'] })
  const errors = []
  const c = await b.newContext()
  c.setDefaultTimeout(7500)
  c.on('page', (p) => p.on('pageerror', (e) => errors.push(String(e))))
  let p = await c.newPage()
  try {
    await p.goto(base + 'bench.html')
    await p.waitForSelector('#review')
    assert.equal(await p.getAttribute('.brand', 'href'), '/minimidi')
    assert.equal(await p.locator('#list button').count(), 30)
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
      const yaml = await download(p, '#detail button:has-text("Hardware YAML")')
      await p.click('#detail a')
      await p.waitForSelector('#edit:enabled')
      assert((await p.innerText('#shopping')).includes(build.name))
      assert.equal(await download(p, '#hardwareYaml'), yaml)
      await p.click('#next')
      await p.click('#next')
      await p.waitForSelector('#project:enabled')
      assert(await p.isDisabled('#compileRack'))
      if (await p.isDisabled('#listen')) throw Error(n + ' ' + (await p.innerText('#checks')))
      const project = await download(p, '#project')
      const rack = await download(p, '#rack')
      assert(project.includes(build.name))
      if (out) {
        await fs.mkdir(out + '/' + n, { recursive: true })
        await fs.writeFile(out + '/' + n + '/firmware.yaml', project)
        await fs.writeFile(out + '/' + n + '/rack.yaml', rack)
      }
      if (['01', '02', '30'].includes(n)) {
        await p.click('#listen')
        await p.waitForSelector('#keys:visible', { timeout: 110000 })
        console.log(n, await p.innerText('#result'))
        if (n !== '01') assert.match(await p.innerText('#result'), /Audio peak/)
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
