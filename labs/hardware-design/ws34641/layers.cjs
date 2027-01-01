const { chromium } = require('playwright')
const assert = require('node:assert/strict')
;(async () => {
  const b = await chromium.launch({ args: ['--no-sandbox', '--disable-audio-output'] })
  const p = await b.newPage()
  p.setDefaultTimeout(7500)
  p.on('pageerror', console.error)
  try {
    await p.addInitScript(() =>
      window.addEventListener('message', (e) => {
        if (e.data?.result?.bin) window.group = e.data.result
      }),
    )
    await p.goto(
      'http://127.0.0.1:8115/hardware-design/wizard.html?items=' +
        (process.env.ITEM || 'pi2040-1') +
        '&goals=synth,pc,stream',
    )
    await p.click('#next')
    const pick = (k) => p.locator('[data-module="' + k + '"]').evaluate((x) => x.click())
    await pick('mpkMini3')
    await pick('apcMk2')
    await p.getByText('Choose instruments per layer', { exact: true }).click()
    await pick('sound.flute')
    await p.getByText('+ Add layer', { exact: true }).click()
    await pick('sound.brass')
    await pick('sound.chime')
    await p.getByText('+ Add layer', { exact: true }).click()
    await pick('sound.organ')
    await p.click('#next')
    await p.waitForSelector('#registers [data-action=focus]', { timeout: 25000 })
    const h = await p.evaluate(async () => {
      const { openRack } = await import('./stage-standard.mjs')
      const r = await openRack(group)
      const event = (n, v = 0) => r.command(0x5a000000 + n, v)
      const regs = () => [0, 1, 2].map((i) => event(0x40000 + i))
      const data = [group.bank, regs()]
      for (const ab of [0, 17]) {
        const pad = (key, on = 127) =>
          event(0x30000 + ab * 256 + (4 - (key >> 3)) * 8 + (key % 8), on)
        pad(28)
        pad(24)
        pad(9)
        data.push(regs())
        pad(29)
        pad(25)
        pad(8)
        data.push(regs())
        pad(26)
        pad(8)
        data.push(regs())
        pad(28)
        pad(25)
        pad(9)
        data.push(regs())
      }
      return data
    })
    console.log(h)
    const seq = [
      [2, 0, 0],
      [2, 3, 0],
      [2, 3, 5],
      [0, 4, 0],
    ]
    assert.deepEqual(h.slice(1), [[1, 0, 0], ...seq, ...seq])
    await p.click('#compileRack')
    await p.waitForSelector('#uf2:visible', { timeout: 30000 })
    console.log(await p.innerText('#built'))
  } catch (e) {
    console.error((await p.innerText('body')).slice(-1500))
    throw e
  } finally {
    await b.close()
  }
})()
