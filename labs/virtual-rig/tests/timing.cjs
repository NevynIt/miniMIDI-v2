// Use headed Chromium's native tabs. Playwright's focus emulation makes them all visible.
const { chromium } = require('playwright')
const { spawn } = require('node:child_process')
const { once } = require('node:events')
const fs = require('node:fs')
const os = require('node:os')
const path = require('node:path')
const assert = require('node:assert/strict')
const sleep = require('node:timers/promises').setTimeout
const base = 'http://127.0.0.1:8106/three/'
const render = process.argv.includes('--render')

// The DevTools pipe is local to this test process. Leave tab throttling enabled.
function launch(dir) {
  const child = spawn(chromium.executablePath(), [
    '--remote-debugging-pipe', '--user-data-dir=' + dir, '--no-first-run', '--no-default-browser-check',
    '--disable-sync', '--disable-background-networking', '--disable-component-update',
    '--host-resolver-rules=MAP * ~NOTFOUND, EXCLUDE 127.0.0.1', '--disable-dev-shm-usage',
    '--no-sandbox', '--mute-audio', '--window-size=1240,970', '--disable-gpu', 'about:blank',
  ], { stdio: ['ignore', 'ignore', 'inherit', 'pipe', 'pipe'] })
  const waiting = new Map()
  let counter = 0
  let buffer = ''
  child.stdio[4].setEncoding('utf8').on('data', chunk => {
    const parts = (buffer + chunk).split('\0')
    buffer = parts.pop()
    for (const part of parts) {
      const { id, result, error } = JSON.parse(part)
      waiting.get(id)?.(result, error)
      waiting.delete(id)
    }
  })
  function call(method, params = {}, sessionId) {
    return new Promise((resolve, reject) => {
      const id = ++counter
      const timer = setTimeout(() => reject(new Error('Timed out at ' + method)), 8000)
      waiting.set(id, (result, error) => {
        clearTimeout(timer)
        if (error) reject(new Error(error.message))
        else resolve(result)
      })
      child.stdio[3].write(JSON.stringify({ id, method, params, sessionId }) + '\0')
    })
  }
  return { child, call }
}

async function open(call, page, root = base) {
  const { targetId } = await call('Target.createTarget', { url: root + page })
  const { sessionId } = await call('Target.attachToTarget', { targetId, flatten: true })
  async function run(expression, userGesture = false) {
    const r = await call('Runtime.evaluate', { expression, returnByValue: true, userGesture }, sessionId)
    if (r.exceptionDetails) throw new Error(r.exceptionDetails.exception.description)
    return r.result.value
  }
  return {
    run, show: () => call('Target.activateTarget', { targetId }),
    key: type => call('Input.dispatchKeyEvent', { type, key: 'a', code: 'KeyA' }, sessionId),
  }
}

const round = n => Number(n.toFixed(2))
function summary(values) {
  values.sort((a, b) => a - b)
  const q = p => round(values[Math.ceil(values.length * p) - 1])
  return { n: values.length, median: q(0.5), p95: q(0.95), max: q(1) }
}
function stats(runs) {
  const delays = runs.flat()
  const jitter = runs.flatMap(run => run.slice(1).map((delay, i) => Math.abs(delay - run[i])))
  return { latenessMs: summary(delays), absIntervalErrorMs: summary(jitter), delaysMs: runs }
}

async function measure(call) {
  const { phrase, pitches } = await import('../web/three/phrase.js')
  const result = { browser: (await call('Browser.getVersion')).product, render, targetsMs: phrase.map(e => e.offset), trials: [] }
  const pages = [await open(call, ''), await open(call, 'sequencer.html'), await open(call, 'synth.html')]
  const roles = ['controller', 'sequencer', 'synth']
  const all = expression => Promise.all(pages.map(page => page.run(expression)))
  for (let i = 0; i < 50; i++) {
    if ((await all('document.querySelector("#status")?.textContent')).every(v => v === '3 / 3 online')) break
    await sleep(100)
  }
  assert.deepEqual(await all('document.querySelector("#routes").textContent'), Array(3).fill('3 active · 0 pending'))
  if (render) {
    await pages[2].show()
    await pages[2].run(`window.AudioContext = class extends AudioContext {
      constructor() { super({ sinkId: { type: 'none' }, sampleRate: 48000 }) }
      createAnalyser() { return window.output = super.createAnalyser() }
    }
    window.peak = () => {
      const buffer = new Float32Array(output.fftSize)
      output.getFloatTimeDomainData(buffer)
      return Math.max(...buffer.map(Math.abs))
    }
    document.querySelector('#audio').click()`, true)
  }
  // Read the same JSON as the trace download without sending it outside the browser.
  await pages[0].run(`window.receipts = []
    const make = URL.createObjectURL
    URL.createObjectURL = blob => { blob.text().then(text => receipts = JSON.parse(text)); return make(blob) }
    HTMLAnchorElement.prototype.click = () => {}`)
  for (let front = 0; front < 3; front++) {
    await pages[front].show()
    await sleep(250)
    const hidden = await all('document.hidden')
    assert.deepEqual(hidden, pages.map((_, i) => i !== front))
    await all(`window.ticks = []; window.testTimer = setInterval(() => ticks.push(performance.now()), 50); true`)
    const runs = { capture: [], voices: [], pads: [] }
    const peaks = []
    for (let i = 0; i < 3; i++) {
      await pages[0].run('document.querySelector("#phrase").click()')
      await sleep(215)
      if (render) {
        const peak = await pages[2].run('peak()')
        assert.ok(peak > 0.003, 'missing local render')
        peaks.push(peak)
      }
      await sleep(1935)
      if (render) assert.equal(await pages[2].run('peak()'), 0, 'missing release')
      await pages[0].run('receipts = []; document.querySelector("#save").click()')
      await sleep(100)
      const rows = await pages[0].run('receipts.filter(e => e.kind === "received")')
      const expected = (front * 3 + i + 1) * 54
      assert.equal(rows.length, expected, 'missing delivery')
      for (const [j, to] of Object.keys(runs).entries()) {
        const batch = rows.slice(-54).filter(e => e.to === to)
        assert.equal(batch.length, 18)
        for (const [k, event] of batch.entries()) {
          assert.equal(event.hidden, hidden[(j + 1) % 3])
          assert.equal(event.due - batch[0].due, phrase[k].offset)
          assert.deepEqual(event.bytes, to === 'pads' ?
            [0x96, pitches.indexOf(phrase[k].bytes[1]), phrase[k].bytes[0] === 0x90 ? 21 : 0] : phrase[k].bytes)
          if (k) assert.ok(event.seq > batch[k - 1].seq && event.stamp >= batch[k - 1].stamp)
        }
        runs[to].push(batch.map(e => round(e.received - e.due)))
      }
    }
    const deltas = await all('clearInterval(testTimer); ticks.slice(1).map((t,i) => t-ticks[i])')
    const trial = { foreground: roles[front], timer50ms: {}, midi: {} }
    if (render) trial.chordPeaks = peaks
    for (const [i, role] of roles.entries()) {
      trial.timer50ms[role] = summary(deltas[i])
      assert.equal(await pages[i].run('document.hidden'), hidden[i])
    }
    for (const [to, samples] of Object.entries(runs)) trial.midi[to] = stats(samples)
    result.trials.push(trial)
    console.log(JSON.stringify(trial, (key, value) => key === 'delaysMs' ? undefined : value))
  }
  await pages[0].show()
  await pages[0].key('rawKeyDown')
  await sleep(175)
  assert.equal(await pages[2].run('document.querySelector("#voices").textContent'), '1 voice')
  await pages[1].show()
  await sleep(200)
  assert.equal(await pages[2].run('document.querySelector("#voices").textContent'), '0 voices')
  await pages[0].key('keyUp')
  console.log('Switching tabs released the held computer key')
  fs.mkdirSync('build', { recursive: true })
  const file = render ? 'build/timing-render.json' : 'build/timing.json'
  fs.writeFileSync(file, JSON.stringify(result, null, 2) + '\n')
}

async function main() {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'rig-timing-'))
  const { child, call } = launch(dir)
  try {
    await measure(call)
  } finally {
    const stopped = once(child, 'close')
    if (child.exitCode === null) await call('Browser.close').catch(() => child.kill())
    await stopped
    fs.rmSync(dir, { recursive: true, force: true })
  }
}

module.exports = { launch, open }
if (require.main === module) main().catch(e => { console.error(e); process.exitCode = 1 })
