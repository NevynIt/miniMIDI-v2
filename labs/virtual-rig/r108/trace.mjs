// Fixed-width telemetry is shared by the exact offline comparison and the browser.
export const cases = ['bank','flash','synth','panic','loss','pressure','late','answer']
export const fields = ('first last playing rec panic enabled pending down held keys pedal voices ' +
  'samples tone kitLamp bassLamp lamps scheduled seqVoices liveKeys bankId flashHits sdHits steals ' +
  'keySession panelSession guestSession drops stale refused blocked').split(' ')
export const stride = fields.length * 4, bar = 96000, stop = 768000, end = stop + 24000
export const hex = n => n.toString(16).padStart(8,'0')

export function render(engine, pass, width) {
  const count = engine._run(pass, width)
  const copy = (p, n) => engine.HEAPU8.slice(p, p + n)
  return {
    blocks:copy(engine._states(), count * stride),
    trace:copy(engine._trace(), engine._traceBytes()),
    stereo:copy(engine._audio(), end * 4),
    mono:copy(engine._folded(), end * 2)
  }
}

export function records(take) {
  return new TextDecoder().decode(take.trace).trim().split('\n').map(line => {
    const [type, ...values] = line.split(',')
    return [type, ...values.map(Number)]
  })
}

export function readBlock(take, i) {
  const words = new Uint32Array(take.blocks.buffer, take.blocks.byteOffset + i * stride, fields.length)
  return Object.fromEntries(fields.map((name,j) => [name,words[j]]))
}

// Return the earliest differing frame across all four streams, including changed
// packets that occur before the first differing audio sample.
export function divergence(left, right) {
  const diffs = []
  for (const stream of ['blocks','trace','stereo','mono']) {
    const a = left[stream], b = right[stream]
    let i = 0
    while (i < a.length && i < b.length && a[i] === b[i]) i++
    if (i === a.length && i === b.length) continue
    let frame, field = stream, expected, actual
    if (stream === 'blocks') {
      const row = Math.floor(i / stride)
      const block = take => row * stride < take.blocks.length ? readBlock(take,row) : {}
      const l = block(left), r = block(right)
      frame = Math.min(l.first ?? end, r.first ?? end)
      field = fields[Math.floor(i % stride / 4)]
      expected = l[field]
      actual = r[field]
    } else if (stream === 'trace') {
      const l = records(left), r = records(right)
      const at = new TextDecoder().decode(a.subarray(0,i)).split('\n').length - 1
      expected = l[at]
      actual = r[at]
      const time = row => !row || row[0] === 'T' ? end : row[1]
      frame = Math.min(time(expected),time(actual))
    } else {
      frame = Math.floor(i / (stream === 'mono' ? 2 : 4))
      if (stream === 'stereo') field += (i % 4 < 2 ? ' L' : ' R')
      const sample = bytes => i < bytes.length ? new DataView(bytes.buffer,bytes.byteOffset).getInt16(i & ~1,true) : null
      expected = sample(a)
      actual = sample(b)
    }
    diffs.push({frame,field,expected,actual})
  }
  return diffs.sort((a,b) => a.frame - b.frame)[0] ?? null
}
