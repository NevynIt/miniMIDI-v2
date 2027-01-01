// Run against Configurator on 8115 and the matching APC lab on 8103.
const assert = require('node:assert/strict')
const fs = require('node:fs/promises')
const { chromium } = require('playwright')
const base = (process.env.DESIGNER_ORIGIN || 'http://127.0.0.1:8115') + '/hardware-design/'
;(async () => {
  const b = await chromium.launch({ args: ['--no-sandbox', '--disable-audio-output'] })
  const errors = []
  const p = await b.newPage({ viewport: { width: 390, height: 854 }, hasTouch: true })
  p.setDefaultTimeout(18000)
  p.on('pageerror', (e) => errors.push(String(e)))
  await p.addInitScript(() => {
    const Original = window.AudioContext
    window.AudioContext = class extends Original {
      createAnalyser() {
        return (window.liveMeter = super.createAnalyser())
      }
    }
  })
  const click = (s) => p.click(s)
  const active = (s) => p.getAttribute(s, 'aria-pressed')
  const showControls = async () => {
    await p.waitForSelector('#stage:visible')
    if ((await p.getAttribute('#advanced', 'aria-expanded')) === 'false') await click('#advanced')
  }
  const open = async (query) => {
    await p.goto(base + 'wizard.html?bench=' + query + '&play=1')
    await p.waitForSelector('#stage:visible')
    await showControls()
    await p.waitForSelector('#rack:enabled')
  }
  const save = async (s) => {
    const [file] = await Promise.all([p.waitForEvent('download'), click(s)])
    return fs.readFile(await file.path())
  }
  const sound = () =>
    p.waitForFunction(() => {
      const a = new Float32Array(1024)
      window.liveMeter?.getFloatTimeDomainData(a)
      return Math.max(...a) > 0.001
    })
  try {
    await p.goto(base + 'bench.html?build=07&board=yd#detail')
    await click('#detail a:has-text("▶ Play")')
    await p.waitForSelector('#stage:visible')
    await showControls()
    assert.match(p.url(), /board=yd.*play=1/)
    assert.match(await p.innerText('#instrument'), /Monitor · Piano/)
    assert.match(await p.innerText('#midiControls'), /Arpeggiator/)
    assert.equal(
      await p.evaluate(() => document.getElementById('stage').dataset.audio === 'running'),
      false,
    )
    const original = await save('#rack')
    assert.doesNotMatch(original.toString(), /sound[.]/)
    await click('#pedal')
    await p.tap('#pads button:nth-child(9)')
    await sound()
    await p.waitForFunction(() => document.querySelector('#notes').textContent === 'E4')
    await click('#pedal')
    await p.waitForFunction(() => document.querySelector('#notes').textContent === 'Ready')
    await p.selectOption('#limits', 'browser')
    await p.selectOption('#tone', 'sound.rhodes')
    await click('#panic')
    await click('#expand')
    await p.locator('#piano').scrollIntoViewIfNeeded()
    const client = await p.context().newCDPSession(p)
    const points = await p.$$eval('#piano .white', (list) =>
      [0, 2, 4].map((i) => {
        const r = list[i].getBoundingClientRect()
        return { id: i + 1, x: r.left + r.width / 2, y: r.bottom - 15 }
      }),
    )
    await client.send('Input.dispatchTouchEvent', { type: 'touchStart', touchPoints: points })
    await p.waitForFunction(() => document.querySelectorAll('#piano .lit').length === 3)
    await sound()
    await client.send('Input.dispatchTouchEvent', { type: 'touchEnd', touchPoints: [] })
    await p.waitForFunction(() => !document.querySelectorAll('#piano .lit').length)
    await click('#expand')
    await click('#views button:has-text("Strip")')
    await p
      .locator('#pads')
      .evaluate((el) => el.scrollIntoView({ block: 'center', behavior: 'instant' }))
    const region = await p.locator('#pads').boundingBox()
    await p.mouse.move(region.x + 8, region.y + 20)
    await p.mouse.down()
    await p.mouse.move(region.x + region.width - 7, region.y + 30, { steps: 10 })
    await p.waitForFunction(() => document.querySelector('#notes').textContent.includes('C6'))
    await p.mouse.up()
    await p.waitForFunction(() => document.querySelector('#notes').textContent === 'Ready')
    await p.selectOption('#groove', '3')
    await click('#overdub')
    await p.keyboard.down('a')
    await p.keyboard.down('d')
    await sound()
    await p.keyboard.up('a')
    await p.keyboard.up('d')
    await click('#views button:has-text("Drums")')
    await p.tap('#pads button:first-child')
    await click('#playLoop')
    assert.equal(await active('#overdub'), 'false')
    const snapshot = await save('#saveSong')
    const song = JSON.parse(snapshot)
    assert(await p.evaluate((file) => validFile('song', file), song))
    assert.deepEqual(
      song.data.patterns[0][3].flat().map((x) => x.n),
      [60, 64],
    )
    assert.equal(song.data.patterns[9][3].flat()[0].n, 36)
    await click('#views button:has-text("32 steps")')
    await click('#clearTrack')
    await click('#pads [data-step="4"]')
    assert.equal(await active('#pads button:nth-child(5)'), 'true')
    await click('#undo')
    assert.equal(await active('#pads button:nth-child(5)'), 'false')
    await p.setInputFiles('#songFile', {
      name: 'bad.json',
      mimeType: 'application/json',
      buffer: Buffer.from('{}'),
    })
    await p.waitForSelector('text=The current loop is unchanged')
    await p.setInputFiles('#songFile', {
      name: 'song.json',
      mimeType: 'application/json',
      buffer: snapshot,
    })
    await p.waitForSelector('text=APC song loaded')
    assert.deepEqual(await save('#saveSong'), snapshot)
    await p.fill('#bpm', '135')
    await p.press('#bpm', 'Tab')
    await p.selectOption('#groove', '1')
    await click('#capture')
    await click('#playLoop')
    await sound()
    await p.waitForFunction(() => document.querySelector('#pads .now')?.dataset.step === '4')
    assert.equal(await p.locator('#beats span:nth-child(2).now').count(), 1)
    await click('#tracks button:last-child')
    assert.equal(await active('#tracks button:last-child'), 'false')
    await click('#capture')
    const take = await save('#take')
    assert(take.length > 500)
    if (process.env.STAGE_AUDIO) await fs.writeFile(process.env.STAGE_AUDIO, take)
    await click('#panic')
    assert.equal(
      await p.evaluate(() => document.getElementById('stage').dataset.audio === 'running'),
      false,
    )
    assert.equal(await active('#playLoop'), 'false')
    assert.deepEqual(await save('#rack'), original)
    console.log(
      'Monitor, arp, multi-touch, slide, overdub, step order, APC song, audio capture and unchanged YAML passed',
    )
    await open('50')
    assert.match(await p.innerText('#instrument'), /APC · Piano/)
    await click('#playLoop')
    await sound()
    assert.match(await p.innerText('#midiControls'), /Firmware Designer/)
    await click('#sound')
    assert.equal(await p.evaluate(() => localStorage.getItem('minimidi.sound')), 'off')
    await open('30')
    await click('#playLoop')
    assert.equal(
      await p.evaluate(() => document.getElementById('stage').dataset.audio === 'running'),
      false,
    )
    await click('#sound')
    await sound()
    assert.match(await p.innerText('#midiControls'), /Room/)
    await click('#back')
    assert.equal(
      await p.evaluate(() => document.getElementById('stage').dataset.audio === 'running'),
      false,
    )
    await click('#next')
    await p.waitForSelector('#stage:visible')
    await showControls()
    assert.equal(await active('#playLoop'), 'false')
    await click('#playLoop')
    await sound()
    await p.evaluate(() => window.dispatchEvent(new Event('blur')))
    assert.equal(
      await p.evaluate(() => document.getElementById('stage').dataset.audio === 'running'),
      false,
    )
    for (const width of [320, 390, 680, 851, 1100]) {
      await p.setViewportSize({ width, height: 800 })
      assert(
        await p.evaluate(
          () =>
            document.documentElement.scrollWidth <= innerWidth &&
            document.querySelector('#stage').scrollWidth <=
              document.querySelector('#stage').clientWidth + 1,
        ),
        width + ' overflow',
      )
    }
    console.log('Sound preference, room effect, resume, panic, focus loss and five widths passed')
    await p.setViewportSize({ width: 375, height: 760 })
    await p.goto(base + 'shop.html')
    const links = await p.$$eval('#grid .buttons a', (list) =>
      list.filter((a) => a.search.includes('play=1')).map((a) => a.href),
    )
    assert.equal(new Set(links).size, 50)
    for (const link of links) {
      await p.goto(link)
      await showControls()
      await click('#playLoop')
      await p.waitForFunction(() => document.querySelector('#notes').textContent.includes('/ 32'))
      assert(await p.evaluate(() => document.getElementById('stage').dataset.audio === 'running'), link)
      await click('#panic')
    }
    assert.deepEqual(errors, [])
    console.log('Direct Play links for all 50 catalogue cards passed')
  } finally {
    if (errors.length) console.error(errors)
    await b.close()
  }
})()
