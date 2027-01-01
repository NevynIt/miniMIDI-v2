const assert = require('node:assert/strict')
const { chromium } = require('playwright')
const origin = process.env.DESIGNER_ORIGIN || 'http://127.0.0.1:8115'
const popup = async (page, selector) =>
  (await Promise.all([page.waitForEvent('popup'), page.click(selector)]))[0]
;(async () => {
  const b = await chromium.launch({ args: ['--no-sandbox'] })
  const errors = []
  try {
    const c = await b.newContext()
    c.setDefaultTimeout(10000)
    c.on('page', (p) => p.on('pageerror', (e) => errors.push(String(e))))
    const parent = await c.newPage()
    await parent.goto(origin + '/')
    const p = await popup(parent, 'a[href="./hardware-design/"]')
    await p.waitForSelector('#interactive')
    const count = await p.locator('.cards li').count()
    assert.equal(count, 45)
    assert.equal(await p.locator('.brand').getAttribute('href'), '/minimidi')
    assert(
      await p.evaluate(() =>
        [...document.querySelectorAll('a[href^="#"]')].every((a) =>
          document.getElementById(a.hash.slice(1)),
        ),
      ),
    )
    for (const width of [320, 390, 768, 1280]) {
      await p.setViewportSize({ width, height: 820 })
      for (const demo of ['bank', 'strip', 'hat', 'duo', 'tdm', 'motion']) {
        await p.click('[data-demo="' + demo + '"]')
        await p.waitForSelector('#saveYaml:enabled')
        await p.click('#pinMap summary')
        assert(
          await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth),
          width + ' ' + demo,
        )
        if (demo === 'bank') {
          assert.match(await p.innerText('#subtotal'), /10 processors.*57\.90/)
          await p.selectOption('#parts select', '2')
          await p.waitForSelector('#saveYaml:enabled')
          assert.match(await p.innerText('#subtotal'), /2 processors.*11\.58/)
        }
      }
      console.log(width, 'px OK')
    }
    await p.click('#parts button')
    await p.click('#reset')
    await p.click('[data-key="duo"]')
    await p.click('[data-key="bridge"]')
    assert.equal(await p.locator('.cards li[data-code="duo"]').count(), 1)
    await p.getByRole('button', { name: /Show all .* pairs/ }).click()
    await p.getByRole('button', { name: 'Use pair' }).click()
    await p.waitForSelector('#saveYaml:enabled')
    assert.match(await p.innerText('#subtotal'), /2 processors/)
    await p.click('[data-demo="strip"]')
    await p.click('#parts button')
    await p.click('#reset')
    await p.fill('#query', 'XIAO ESP32')
    await p.click('.cards button')
    await p.waitForSelector('#saveYaml:enabled')
    assert(await p.isDisabled('#openFW'))
    const esp = await popup(p, '#openHD')
    await esp.waitForSelector('#pin-audit[open]')
    assert.match(await esp.innerText('#pin-audit'), /GPIO43/)
    await esp.close()
    await p.click('#parts button')
    await p.click('#reset')
    await p.click('[data-key="hub"]')
    await p.click('[data-key="audio"]')
    assert.equal(await p.locator('.cards li').count(), 1)
    assert.equal(await p.locator('.cards li').getAttribute('data-code'), 'fruit')
    await p.click('[data-key="strip"]')
    assert.match(await p.innerText('output'), /^0 of /)
    await p.click('#pairs button')
    await p.waitForSelector('#saveYaml:enabled')
    assert.equal(await p.locator('#parts .line').count(), 2)
    await p.click('[data-demo="hat"]')
    await p.waitForSelector('#saveYaml:enabled')
    const hd = await popup(p, '#openHD')
    await hd.waitForSelector('#pin-audit[open]')
    assert.match(await hd.innerText('#pin-audit'), /GP28/)
    assert.match(await hd.innerText('#pin-audit'), /GP43/)
    assert.equal(await hd.inputValue('#name'), 'RP2350-PiZero + LCD HAT')
    assert.equal(await parent.inputValue('#name'), 'Untitled design')
    const [file] = await Promise.all([hd.waitForEvent('download'), hd.click('#save')])
    const clean = await b.newPage()
    await clean.goto(origin + '/')
    const [picker] = await Promise.all([clean.waitForEvent('filechooser'), clean.click('#open')])
    await picker.setFiles(await file.path())
    await clean.waitForFunction(() => document.querySelector('#name').value.includes('PiZero'))
    assert.match(await clean.locator('#pin-totals').textContent(), /22 GPIO/)
    await clean.close()
    console.log('Hardware Designer and fresh YAML reload OK')
    if (await hd.locator('#openFirmware').count()) {
      await hd.click('a[href="#handoff"]')
      const fw = await popup(hd, '#openFirmware')
      await fw.waitForSelector('.fw-top:has-text("PiZero")')
      assert.equal(await fw.inputValue('#fwTarget'), 'rp2350')
      const [project] = await Promise.all([fw.waitForEvent('download'), fw.click('[data-fw="save"]')])
      const yaml = await require('node:fs/promises').readFile(await project.path(), 'utf8')
      for (const expected of [
        'miniMIDI.firmware-project',
        'guide_hat',
        'GP43',
        'GP28',
        'waveshareHatLcd',
      ])
        assert(yaml.includes(expected))
      await fw.click('[data-fw="play"]')
      await fw.waitForFunction(
        () =>
          /Browser replay ready/.test(document.querySelector('#fwProgress')?.textContent) ||
          document.querySelector('#fwProgress.fw-error'),
        null,
        { timeout: 90000 },
      )
      assert.match(await fw.innerText('#fwProgress'), /Browser replay ready/)
      console.log('Saved rack retained HAT GPIOs and local WebAssembly replay worked')
      await fw.close()
      console.log('Hardware Designer → Firmware Designer OK')
    }
    await p.click('[data-demo="tdm"]')
    await p.waitForSelector('#saveYaml:enabled')
    const direct = await popup(p, '#openFW')
    await direct.waitForSelector('.fw-top:has-text("Wired R9")')
    assert.match(await direct.innerText('#fwWorkshop'), /2 processors/)
    console.log('Guide → Firmware Designer OK')
    assert.deepEqual(errors, [])
  } finally {
    await b.close()
  }
})().catch((e) => {
  console.error(e)
  process.exitCode = 1
})
