const { chromium } = require('playwright')
const assert = require('node:assert/strict')
const fs = require('node:fs/promises')
const dir = process.argv[2]
assert(dir, 'Pass a PiZero build directory')
const file = dir + '/Clip.wav'
// One quarter second, longer than the 16 KiB streaming window.
const wave = Buffer.alloc(24044)
for (const [at, value] of [
  [0, 'RIFF'],
  [8, 'WAVEfmt '],
  [36, 'data'],
])
  wave.write(value, at)
for (const [at, value] of [
  [4, 24036],
  [16, 16],
  [24, 48000],
  [28, 96000],
  [40, 24000],
])
  wave.writeUInt32LE(value, at)
for (const [at, value] of [
  [20, 1],
  [22, 1],
  [32, 2],
  [34, 16],
])
  wave.writeUInt16LE(value, at)
for (let i = 0; i < 12000; i++)
  wave.writeInt16LE(Math.round(15000 * Math.sin(i * 0.18)), 44 + i * 2)
;(async () => {
  await fs.writeFile(file, wave)
  const b = await chromium.launch({ args: ['--no-sandbox', '--disable-audio-output'] })
  const p = await b.newPage()
  const mode = process.env.MODE || 'stream'
  p.setDefaultTimeout(7500)
  p.on('pageerror', console.error)
  p.on('console', (msg) => {
    if (msg.type() === 'error') console.log(msg.text().slice(-200))
  })
  try {
    await p.addInitScript(() =>
      window.addEventListener('message', (e) => {
        if (e.data?.result?.bin) window.group = e.data.result
        if (e.data?.error) console.error(e.data.error)
      }),
    )
    await p.addInitScript(() => {
      let active = false,
        tx
      window.transferred = []
      const port = {
        async open() {
          if (active) throw Error('serial port still in use')
          active = true
          this.readable = new ReadableStream({
            start(c) {
              tx = c
            },
          })
          this.writable = new WritableStream({
            write(buf) {
              const text = new TextDecoder().decode(buf).trim()
              const reply = (s) => tx.enqueue(new TextEncoder().encode(s + '\n'))
              if (text === 'id')
                return reply('MMHW2 rp2040-pizero ' + (window.done ? 'rack' : 'idle'))
              if (text === 'dir') return reply('F 436c69702e776176')
              if (text === 'next') return reply('END')
              if (text === 'media') return reply('MEDIA 0')
              if (text === 'ready') return reply('OK')
              const [cmd, arg, data] = text.split(' ')
              if (cmd === 'rack') {
                window.lengthWanted = parseInt(arg, 16)
                window.transferred = []
              } else if (cmd === 'data') {
                if (transferred.length !== parseInt(arg, 16)) return reply('ERR offset')
                transferred.push(...data.match(/../g).map((v) => parseInt(v, 16)))
              } else if (cmd === 'commit' && lengthWanted === transferred.length) window.done = true
              else return reply('ERR unexpected')
              reply('OK')
            },
          })
        },
        async close() {
          active = false
        },
      }
      Object.defineProperty(navigator, 'serial', { value: { requestPort: async () => port } })
    })
    p.on('dialog', (d) => d.accept())
    await p.goto(
      'http://127.0.0.1:8115/hardware-design/wizard.html?items=pi2040-1&goals=synth,host,pc,sd,stream',
    )
    await p.click('#next')
    const pick = (k) => p.locator('[data-module="' + k + '"]').evaluate((x) => x.click())
    await pick('mpkMini3')
    await p.getByText('Choose instruments per layer', { exact: true }).click()
    await pick('sound.piano')
    await pick('sound.wav-' + mode)
    await p.getByText('Browse SD over USB').click()
    await p.selectOption('[aria-label="SD files"]', 'Clip.wav')
    await p.getByText('Open folder or use WAV').click()
    assert.equal(await p.locator('.sampleMount input').first().inputValue(), 'Clip.wav')
    await p.locator('.sampleMount input[type=file]').first().setInputFiles(file)
    await p.click('#next')
    await p.waitForFunction(
      () =>
        window.group ||
        document.querySelector('#alert').textContent ||
        document.querySelector('#stageMessage').textContent.includes('Error'),
      null,
      { timeout: 20000 },
    )
    const h = await p.evaluate(async () => {
      const { openRack } = await import('./stage-standard.mjs')
      const r = await openRack(group)
      r.command(60, 127)
      const data = []
      for (let i = 0; i < 330; i++) {
        const v = r.block()
        const a = new Int16Array(v.buffer, v.byteOffset, 32)
        for (const x of a) data.push(x)
      }
      return { data, peak: Math.max(...data), first: data.slice(0, 12), bytes: group.media?.length }
    })
    await fs.writeFile(dir + '/Clip.pcm', Buffer.from(Int16Array.from(h.data).buffer))
    console.log(mode, h.first)
    assert(h.peak > 0)
    await p.click('#compileRack')
    await p.waitForSelector('#uf2:visible', { timeout: 24000 })
    console.log(await p.innerText('#built'))
    for (const [id, extension] of [
      ['uf2', '.uf2'],
      ['project', '.yaml'],
    ]) {
      const [file] = await Promise.all([p.waitForEvent('download'), p.click('#' + id)])
      await file.saveAs(dir + '/' + mode + extension)
    }
    await p.click('#sendRack')
    await p.waitForFunction(() =>
      document.querySelector('#built').textContent.includes('Rack loaded'),
    )
    const record = Buffer.from(await p.evaluate(() => transferred))
    const uf2 = await fs.readFile(dir + '/' + mode + '.uf2'),
      blocks = []
    for (let i = 0; i < uf2.length; i += 512)
      if (uf2.readUInt32LE(i + 12) >= 0x10020000) blocks.push(uf2.subarray(i + 32, i + 288))
    assert.deepEqual(record, Buffer.concat(blocks).subarray(0, record.length))
    if (mode === 'stream') {
      await p.goto('http://127.0.0.1:8103/standard/planner.html?plan=build')
      await p.setInputFiles('#fwOpen', dir + '/stream.yaml')
      await p.waitForSelector('[data-sample]')
      assert.equal(await p.inputValue('[data-sample] input[name=path]'), 'Clip.wav')
      await p.setInputFiles('[data-sample] input[name=wav]', file)
      await p.waitForSelector('[data-sample] label:has-text("Clip.wav")')
      await p.click('[data-fw=build]')
      await p.waitForSelector('[data-fw=resident]', { timeout: 30000 })
      await p.click('[data-fw=resident]')
      await p.waitForSelector(':text("Rack loaded into RAM")')
      assert.deepEqual(record, Buffer.from(await p.evaluate(() => transferred)))
      const programs = await p.evaluate(async () => {
        const { sampleImport } = await import('./designer/sample-media.js')
        const { referenceFiles } = await import('./native/sampler/render.js')
        const out = []
        for (const decent of [false, true]) {
          const files = referenceFiles(decent)
          const bank = await sampleImport({ files })
          const wav = await sampleImport({ files, index: 0, key: 60 })
          out.push([bank.programs[0], wav.size])
        }
        return out
      })
      console.log(programs)
      for (const [name, size] of programs) assert(name && size > 44)
    }
  } catch (e) {
    console.error((await p.innerText('body')).slice(-1600))
    throw e
  } finally {
    await b.close()
  }
})()
