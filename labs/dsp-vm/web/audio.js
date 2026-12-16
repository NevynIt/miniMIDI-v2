export function wav(channels, rate) {
  const n = channels[0].length,
    count = channels.length
  const bytes = new ArrayBuffer(44 + n * count * 2),
    view = new DataView(bytes)
  function label(i, s) {
    for (let j = 0; j < s.length; j++) view.setUint8(i + j, s.charCodeAt(j))
  }
  function u32(i, x) {
    view.setUint32(i, x, true)
  }
  function u16(i, x) {
    view.setUint16(i, x, true)
  }
  label(0, 'RIFF')
  u32(4, bytes.byteLength - 8)
  label(8, 'WAVEfmt ')
  u32(16, 16)
  u16(20, 1)
  u16(22, count)
  u32(24, rate)
  u32(28, rate * 2 * count)
  u16(32, 2 * count)
  u16(34, 16)
  label(36, 'data')
  u32(40, bytes.byteLength - 44)
  for (let i = 0; i < n; i++)
    for (let c = 0; c < count; c++)
      view.setInt16(
        44 + 2 * (i * count + c),
        Math.round(32767 * Math.max(-1, Math.min(1, channels[c][i]))),
        true,
      )
  return new Blob([bytes], { type: 'audio/wav' })
}
export function generate(kind, rate) {
  const make = (ch) =>
    Float32Array.from({ length: rate * 2 }, (_, i) => {
      const t = i / rate,
        beat = t % 0.5
      if (kind === 'tone') return 0.45 * Math.sin(2 * Math.PI * 220 * t)
      if (kind !== 'demo') return 0
      const kick =
        0.64 * Math.sin(2 * Math.PI * (60 * beat + 3 * (1 - Math.exp(-beat * 60)))) * Math.exp(-beat * 12)
      const tone =
        0.29 * Math.sin(2 * Math.PI * [220, 330, 440, 275][Math.floor(t * 2)] * t) * Math.exp(-beat * 4)
      return ch ? kick : kick + tone
    })
  return [make(0), make(1)]
}
export function paint(canvas, series, spectrum = false) {
  const scale = devicePixelRatio || 1,
    w = (canvas.width = canvas.clientWidth * scale),
    h = (canvas.height = canvas.clientHeight * scale)
  const g = canvas.getContext('2d')
  g.lineWidth = scale
  g.strokeStyle = '#253034'
  g.beginPath()
  for (let n = 0; n < 17; n++) {
    g.moveTo((n * w) / 16, 0)
    g.lineTo((n * w) / 16, h)
  }
  for (let n = 0; n < 9; n++) {
    g.moveTo(0, (n * h) / 8)
    g.lineTo(w, (n * h) / 8)
  }
  g.stroke()
  g.strokeStyle = '#384649'
  g.beginPath()
  g.moveTo(0, h / 2)
  g.lineTo(w, h / 2)
  g.stroke()
  series.forEach(([values, color]) => {
    if (!values?.length) return
    g.strokeStyle = color
    g.lineWidth = 1.6 * scale
    g.beginPath()
    // Preserve isolated peaks when many samples land on one screen pixel.
    const stride = Math.max(1, Math.ceil(values.length / w))
    for (let i = 0; i < values.length; i += stride) {
      let lo = values[i],
        hi = lo
      for (let j = i + 1; j < Math.min(i + stride, values.length); j++) {
        lo = Math.min(lo, values[j])
        hi = Math.max(hi, values[j])
      }
      const x = (i * w) / Math.max(values.length - 1, 1)
      const y = (v) =>
        spectrum ? h * Math.max(0.13, Math.min(1, -v / 96)) : h * (0.5 - 0.43 * Math.max(-1, Math.min(1, v)))
      g.lineTo(x, y(hi))
      if (hi !== lo) g.lineTo(x, y(lo))
    }
    g.stroke()
  })
}
// Hann-window DFT for a stopped preview. Live audio uses the browser analyser.
export function spectrum(x) {
  const n = Math.min(1024, x.length)
  return Float32Array.from({ length: n / 2 }, (_, k) => {
    let re = 0,
      im = 0
    for (let i = 0; i < n; i++) {
      const a = (2 * Math.PI * i) / n,
        v = x[i] * (0.5 - 0.5 * Math.cos(a))
      re += v * Math.cos(k * a)
      im -= v * Math.sin(k * a)
    }
    return 20 * Math.log10((Math.hypot(re, im) * 4) / n + 1e-10)
  })
}
