// Rebuild using the two running Labs services. No USB access.
const { chromium } = require('playwright')
const assert = require('node:assert/strict')
const path = require('node:path')
const fs = require('node:fs')
const [src, out] = process.argv.slice(2)
;(async () => {
  const b = await chromium.launch({ args: ['--no-sandbox', '--disable-audio-output'] })
  try {
    for (const variant of ['Live', 'Steps']) {
      const f = await b.newPage({ viewport: { width: 1360, height: 1040 } })
      f.setDefaultTimeout(15500)
      const errors = []
      f.on('pageerror', (e) => errors.push(e.message))
      await f.goto(
        (process.env.APC_ORIGIN || 'http://127.0.0.1:8103') + '/standard/planner.html?plan=build',
      )
      const save = async (sel, file) => {
        const [download] = await Promise.all([f.waitForEvent('download'), f.click(sel)])
        await download.saveAs(file)
      }
      const target = path.join(out, 'WS34641-' + variant)
      for (let i = 0; i < 2; i++) {
        const source = i ? target + '.yaml' : path.join(src, 'WS34641-' + variant + '.yaml')
        if (i) await f.reload()
        await f.setInputFiles('#fwOpen', source)
        await f.waitForSelector('.fw-top:has-text("WS34641")')
        assert.equal(await f.locator('#fwSlot option').count(), 64)
        assert.equal(await f.locator('[data-fw=shorten]').count(), 0)
        await f.click('[data-fw=build]')
        await f.waitForSelector('[data-fw=host]', { timeout: 100000 })
        const filename = target + (i ? '.reopened' : '') + '.uf2'
        await save('[data-fw=host]', filename)
        if (i) {
          assert.deepEqual(fs.readFileSync(filename), fs.readFileSync(target + '.uf2'))
          fs.unlinkSync(filename)
        } else {
          console.log(
            variant,
            (await f.innerText('body')).match(/Linked group[^\n]+|750 blocks[^\n]+|Ready · [^\n]+/g),
          )
          await save('[data-fw=save]', target + '.yaml')
          await save('[data-fw=group]', target + '.mmg')
          assert.equal(await f.locator('[data-fw=uf2], [data-fw=test]').count(), 0)
          const mmg = fs.readFileSync(target + '.mmg')
          const tail = mmg.length - 56
          assert.equal(mmg.toString('ascii', tail + 32, tail + 36), 'MM2S')
          assert.equal(mmg.readUInt32LE(tail), 128 * 1024)
          assert(mmg.readUInt32LE(tail + 16) > 65536)
          assert(mmg.readUInt32LE(tail + 20) >= 16 * 1024)
          assert(mmg.readUInt32LE(tail + 24) & 1)
          await f.locator('[data-fw=host]').scrollIntoViewIfNeeded()
          await f.screenshot({ path: target + '.png' })
        }
      }
      if (variant === 'Steps' && process.env.CHECK_PLACEMENT) {
        const { load, dump } = await import('../../../configurator/web/vendor/js-yaml.mjs')
        const input = load(fs.readFileSync(target + '.yaml', 'utf8'))
        assert.equal(input.plan.settings.tracks.length, 14)
        for (const t of input.plan.settings.tracks) {
          assert.equal(t.slots, 16)
          t.slots = 32
        }
        input.plan.settings.cpus[0].unitKiB = 1
        input.input.slot = 68
        await f.reload()
        await f.setInputFiles('#fwOpen', {
          name: 'expanded.yaml',
          mimeType: 'application/yaml',
          buffer: Buffer.from(dump(input, { noRefs: true })),
        })
        await f.waitForSelector('#fwSlot option[value="128"]', { state: 'attached' })
        assert.equal(await f.inputValue('#fwSlot'), '68')
        await f.click('[data-fw=build]')
        await f.waitForSelector('[data-fw=host]', { timeout: 100000 })
        await save('[data-fw=host]', target + '-M68.uf2')
        console.log('Selected M68, 128 × 1 KiB slots, 14 × 32 buffers')
      }
      assert.deepEqual(errors, [])
      await f.close()
    }
  } finally {
    await b.close()
  }
})()
