// Exercise Web Serial without requesting hardware or writing any drive.
const { chromium } = require('playwright')
const assert = require('node:assert/strict')
const base = (process.env.DESIGNER_ORIGIN || 'http://127.0.0.1:8115') + '/hardware-design/'
;(async () => {
  const b = await chromium.launch({ args: ['--no-sandbox'] })
  try {
    const p = await b.newPage({ viewport: { width: 390, height: 844 } })
    p.on('pageerror', console.error)
    p.on('dialog', (d) => d.accept())
    p.setDefaultTimeout(5000)
    await p.addInitScript(() => {
      window.mode = 'mm2'
      window.sent = []
      window.opened = false
      let tx
      const port = {
        async open() {
          if (opened) throw Error('Port left open')
          window.opened = true
          this.readable = new ReadableStream({
            start(c) {
              tx = c
            },
          })
          this.writable = new WritableStream({
            write(bytes) {
              const cmd = new TextDecoder().decode(bytes).trim()
              sent.push(cmd)
              const say = (s) => {
                const b = new TextEncoder().encode(s + '\n')
                tx.enqueue(b.slice(0, 4))
                tx.enqueue(b.slice(4))
              }
              if (cmd === 'id') {
                if (['mm2', 'active', 'other'].includes(mode))
                  return say(
                    'MM2 ' +
                      (mode === 'other' ? 'rp2350' : 'rp2040') +
                      ' abcdefab01020304 4d4d0201 1 ' +
                      Number(mode === 'active'),
                  )
                if (mode === 'resident') return say('MMHW2 rp2040-pizero idle')
                return say('MMHW1 rp2040-pizero ' + (mode === 'ram' ? 'ram' : 'rack'))
              }
              if (cmd === 'bootsel') return say('OK')
              if (mode === 'absent') return say('CHECK1 0000000000|END')
              if (mode === 'crc') return say('CHECK1 1100010002|END')
              say(
                'CHECK1 2100010002|MIDI 0010309e8000101010000000' +
                  (cmd === 'scan' ? '0' : '1') +
                  '3c01 MPK mini 3|END',
              )
            },
          })
        },
        async close() {
          window.opened = false
        },
      }
      Object.defineProperty(navigator, 'serial', { value: { requestPort: async () => port } })
    })
    await p.goto(base + 'wizard.html#loader')
    assert(await p.isVisible('#loaderFile'))
    for (const value of ['rp2040-usb', 'rp2040-pizero']) {
      await p.selectOption('#loaderBoard', value)
      const href = await p.getAttribute('#loaderFile', 'href')
      assert.equal(href, value + '-loader.uf2')
      const loader = await (await p.request.get(base + href)).body()
      assert.equal(loader.readUInt32LE(loader.length - 500), 0x10020000)
      assert.equal(loader.readUInt32LE(loader.length - 480), 0)
    }
    await p.click('#restartLoader')
    await p.waitForFunction(() => sent.includes('bootsel') && !opened)
    assert.deepEqual(await p.evaluate(() => sent), ['id', 'bootsel'])
    await p.goto(
      base +
        'wizard.html?items=pi2040-1&goals=synth,bridge,seq,monitor,host,pc,usb,sd,stream,expand#piCheck',
    )
    const start = () => p.click('#checkHardware')
    const idle = () =>
      p.waitForFunction(() => !opened && !document.querySelector('#checkHardware').disabled)
    await start()
    await idle()
    assert.deepEqual(await p.evaluate(() => sent), ['id'])
    await p.click('#checkLoader summary')
    assert(await p.isVisible('#checkBoot'))
    const res = await p.request.get(base + 'rp2040-pizero-check.uf2')
    const data = await res.body()
    assert(data.length && data.length % 512 === 0)
    for (let off = 0; off < data.length; off += 512) {
      const field = (n) => data.readUInt32LE(off + 4 * n)
      assert.deepEqual([0, 1, 2, 3, 4, 5, 6, 7, 127].map(field), [
        0xa324655,
        0x9e5d5157,
        0x2000,
        0x20000000 + off / 2,
        256,
        off / 512,
        data.length / 512,
        0xe48bff56,
        0xab16f30,
      ])
      assert(field(3) + 256 <= 0x20042000)
    }
    await p.click('#checkBoot')
    await idle()
    assert.deepEqual(await p.evaluate(() => sent), ['id', 'id', 'bootsel'])
    for (const mode of ['other', 'active', 'ram', 'rack', 'resident', 'absent', 'crc']) {
      await p.evaluate((m) => (window.mode = m), mode)
      await start()
      if (mode === 'other' || mode === 'active') {
        await idle()
        assert(!(await p.isVisible('#checkBoot')) || (await p.isDisabled('#checkBoot')))
        continue
      }
      await p.waitForSelector('#checkResults li')
      if (['ram', 'rack', 'resident'].includes(mode)) {
        await p.waitForSelector('#checkResults :text("Note 60 on channel 1")')
        const text = await p.innerText('#checkResults')
        for (const word of ['CRC verified', 'USB hub', 'MPK mini 3', 'Hub port 3'])
          assert(text.includes(word), text)
      } else
        assert(
          (await p.innerText('#checkResults')).includes(
            mode === 'absent' ? 'No response' : 'CRC failed',
          ),
        )
      await p.click('#stopCheck')
      await idle()
    }
    assert.equal(await p.evaluate(() => sent.filter((x) => x === 'bootsel').length), 1)
    console.log(
      'PiZero RAM-only addresses, idle MM2, resident loader, wrong and busy receiver, SD, hub, keys, cleanup passed',
    )
  } finally {
    await b.close()
  }
})().catch((e) => {
  console.error(e)
  process.exitCode = 1
})
