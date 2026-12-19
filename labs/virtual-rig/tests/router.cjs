// Exercise malformed or delayed peers using the real module worker in Chromium.
const { chromium } = require('playwright')
const assert = require('node:assert/strict')

async function test(browser) {
  const page = await browser.newPage()
  await page.goto('http://127.0.0.1:8106/three/ports.js')
  const result = await page.evaluate(async () => {
    const { clock } = await import('./ports.js')
    function join(role, responsive = true) {
      const worker = new SharedWorker('router.js', { name: 'router-check', type: 'module' })
      const post = data => worker.port.postMessage(data)
      const events = []
      const listeners = new Set()
      function until(match, timeout = 3000) {
        const previous = events.find(match)
        if (previous) return Promise.resolve(previous)
        return new Promise((resolve, reject) => {
          const timer = setTimeout(() => reject(new Error(role + ' timed out at ' + match)), timeout)
          listeners.add(function listener(data) {
            if (!match(data)) return
            listeners.delete(listener)
            clearTimeout(timer)
            resolve(data)
          })
        })
      }
      worker.port.onmessage = ({ data }) => {
        events.push(data)
        for (const listener of listeners) listener(data)
        if (!responsive) return
        if (data.type === 'ping') post({ type: 'alive', hidden: false })
        if (data.type === 'midi') post({ type: 'ack', seq: data.seq, epoch: 0, received: clock() })
      }
      post({ type: 'join', role, hidden: false })
      return { post, until, events, worker }
    }
    const keys = join('controller')
    const synth = join('synth')
    const stuck = join('sequencer', false)
    const ready = state => state.type === 'state' && Object.keys(state.online).length === 3
    await keys.until(ready)
    const send = events => keys.post({ type: 'send', epoch: 0, events })
    const edit = (from, to, enabled, revision) => keys.post({ type: 'edit', from, to, enabled, revision })
    edit('pads', 'keys', true, 0)
    edit('keys', 'pads', true, 0)
    edit('keys', 'voices', true, 0)
    edit('keys', 'voices', false, 0)
    const snapshot = await keys.until(e => e.type === 'state' && e.revision === 1)
    for (const bytes of [[0x90, 60], [0x90, -1, 0], [0x90, 60, 128], [0xf8, 0, 0]]) {
      send([{ bytes, due: clock() }])
    }
    const t = clock() + 120
    send([
      { due: t + 5, bytes: [0x90, 62, 0] },
      { due: t, bytes: [0x90, 62, 110] },
      { due: t, bytes: [0x91, 62, 77] },
    ])
    await synth.until(e => e.type === 'midi' && e.bytes[2] === 0)
    send([{ due: t - 10, bytes: [0x81, 62, 13] }])
    await synth.until(e => e.type === 'midi' && e.bytes[0] === 0x81)
    const ordered = synth.events.filter(e => e.type === 'midi')
    // Keep an unacknowledging capture port full while the synth continues to drain.
    for (let i = 0; i < 140; i++) {
      const due = clock()
      send([{ due, bytes: [0x90, i % 128, 96] }])
      await synth.until(e => e.type === 'midi' && e.seq === 5 + i)
    }
    // A scheduled attack must not go to a replacement generation.
    await keys.until(e => e.entry?.kind === 'sink full')
    synth.post({ type: 'send', epoch: 0, events: [{ due: clock() + 500, bytes: [0x96, 0, 21] }] })
    // The error from the same port proves that the worker saw the scheduled message first.
    synth.post({ type: 'send', epoch: 0, events: [{ due: clock(), bytes: [0x90, 60, 127] }] })
    await synth.until(e => e.type === 'error')
    const old = snapshot.online.controller.gen
    keys.post({ type: 'bye' })
    await synth.until(e => e.type === 'state' && e.revision === 1 && !e.online.controller)
    const fresh = join('controller')
    const next = await fresh.until(ready)
    const stalled = await fresh.until(e => e.entry?.kind === 'expired', 11500)
    const replacement = join('sequencer')
    await replacement.until(ready)
    const now = clock()
    fresh.post({ type: 'send', epoch: 0, events: [{ due: now, bytes: [0x90, 70, 96] }] })
    await replacement.until(e => e.type === 'midi')
    await synth.until(e => e.type === 'midi' && e.due === now)
    return {
      errors: keys.events.filter(e => e.type === 'error').map(e => e.reason),
      ordered, old, current: next.online.controller.gen,
      freshPads: fresh.events.filter(e => e.type === 'midi').length,
      receivedByStuck: stuck.events.filter(e => e.type === 'midi').length,
      afterStall: replacement.events.filter(e => e.type === 'midi').map(e => e.bytes),
      expired: stalled.entry.role,
      healthy: synth.events.filter(e => e.type === 'midi').length,
    }
  })
  assert.equal(result.errors.filter(e => e === 'Invalid cable').length, 2)
  assert.equal(result.errors.filter(e => e.startsWith('Wiring changed')).length, 1)
  assert.equal(result.errors.filter(e => e.startsWith('Invalid MIDI')).length, 4)
  assert.deepEqual(result.ordered.map(e => e.bytes), [[144, 62, 110], [145, 62, 77], [144, 62, 0], [129, 62, 13]])
  assert.deepEqual(result.ordered.map(e => e.stamp - result.ordered[0].stamp), [0, 0, 5, 5])
  assert.equal(result.ordered.at(-1).stamp - result.ordered.at(-1).due, 15)
  assert.ok(result.current > result.old)
  assert.equal(result.freshPads, 0)
  assert.equal(result.receivedByStuck, 128)
  assert.equal(result.healthy, 145)
  assert.equal(result.expired, 'sequencer')
  assert.deepEqual(result.afterStall, [[144, 70, 96]])
  console.log('Invalid bytes and patches, stale edit, ties, late stamp and stale generation passed')
  console.log('Stalled capture capped at 128 and expired. Healthy synth received all 145 messages')
}

chromium.launch().then(async browser => {
  try { await test(browser) } finally { await browser.close() }
}).catch(e => { console.error(e); process.exitCode = 1 })
