export function wav(channels, rate, pcm16 = false) {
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
        pcm16 ? channels[c][i] : Math.round(32767 * Math.max(-1, Math.min(1, channels[c][i]))),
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
      if (kind === 'voice') {
        const x = t % 1
        const a = x < 0.5 ? 0.38 : 0.86,
          u = (x % 0.5) - 0.07
        if (u < 0 || u >= 0.23) return 0
        const phi = 2 * Math.PI * (142 * u - 31 * u * u)
        return (
          a *
          Math.min(1, u * 120) *
          (1 - u / 0.23) *
          (0.56 * Math.sin(phi) + 0.25 * Math.sin(3 * phi) + 0.19 * Math.sin(6 * phi))
        )
      }
      if (kind !== 'demo') return 0
      const kick =
        0.64 * Math.sin(2 * Math.PI * (60 * beat + 3 * (1 - Math.exp(-beat * 60)))) * Math.exp(-beat * 12)
      const tone =
        0.29 * Math.sin(2 * Math.PI * [220, 330, 440, 275][Math.floor(t * 2)] * t) * Math.exp(-beat * 4)
      return ch ? kick : kick + tone
    })
  return [make(0), make(1)]
}
export function paint(canvas, series, spectrum = false, rate = 48000) {
  const scale = devicePixelRatio || 1,
    w = (canvas.width = canvas.clientWidth * scale),
    h = (canvas.height = canvas.clientHeight * scale)
  const g = canvas.getContext('2d')
  if (spectrum) return drawSpectrum(g, w, h, scale, series, rate)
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
      const y = (v) => h * (0.5 - 0.43 * Math.max(-1, Math.min(1, v)))
      g.lineTo(x, y(hi))
      if (hi !== lo) g.lineTo(x, y(lo))
    }
    g.stroke()
  })
}
// One Hann-window FFT for live and stopped displays. Return single-sided dBFS.
export function spectrum(x) {
  const n = 2 ** Math.floor(Math.log2(Math.min(8192, x.length)))
  if (n < 2) return new Float32Array()
  const re = new Float64Array(n),
    im = new Float64Array(n)
  for (let i = 0, j = 0; i < n; i++) {
    re[j] = x[i] * (0.5 - 0.5 * Math.cos((2 * Math.PI * i) / n))
    let bit = n >> 1
    while (j & bit) {
      j ^= bit
      bit >>= 1
    }
    j |= bit
  }
  for (let len = 2; len <= n; len *= 2) {
    for (let k = 0; k < len / 2; k++) {
      const c = Math.cos((2 * Math.PI * k) / len),
        s = -Math.sin((2 * Math.PI * k) / len)
      for (let i = k; i < n; i += len) {
        const j = i + len / 2,
          r = c * re[j] - s * im[j],
          q = s * re[j] + c * im[j]
        re[j] = re[i] - r
        im[j] = im[i] - q
        re[i] += r
        im[i] += q
      }
    }
  }
  return Float32Array.from(
    { length: n / 2 },
    (_, i) => 20 * Math.log10(Math.max(1e-10, (Math.hypot(re[i], im[i]) * (i ? 4 : 2)) / n)),
  )
}
function drawSpectrum(g, width, height, d, series, rate) {
  g.scale(d, d)
  const w = width / d,
    h = height / d,
    left = 33,
    top = 32,
    base = h - 23
  const X = (f) => left + ((w - left - 8) * Math.log(f / 20)) / Math.log(rate / 40)
  const Y = (db) => top + (base - top) * Math.min(1, Math.max(0, -db / 96))
  g.font = '10px monospace'
  g.fillStyle = '#9aa8b2'
  g.strokeStyle = '#293339'
  g.lineWidth = 1
  g.beginPath()
  for (let db = 0; db >= -96; db -= 24) {
    g.moveTo(left, Y(db))
    g.lineTo(w, Y(db))
    g.fillText(db, 6, Y(db) + 3)
  }
  let last = -50
  for (const f of [20, 30, 50, 100, 200, 300, 500, 1000, 2000, 3000, 5000, 10000, 20000]) {
    const x = X(f)
    if (x > w - 12) break
    g.moveTo(x, top)
    g.lineTo(x, base)
    if (x - last > 31) {
      g.fillText(f >= 1000 ? f / 1000 + 'k' : f, x - 6, h - 6)
      last = x
    }
  }
  g.stroke()
  for (const [values, color] of series) {
    if (!values?.length) continue
    g.beginPath()
    g.strokeStyle = color
    g.lineWidth = 1.6
    let px = -1,
      peak = -Infinity
    for (let k = Math.ceil((40 * values.length) / rate); k < values.length; k++) {
      const x = Math.floor(X((k * rate) / (2 * values.length)))
      if (x !== px) {
        if (px >= 0) g.lineTo(px, Y(peak))
        px = x
        peak = values[k]
      } else peak = Math.max(peak, values[k])
    }
    if (px >= 0) g.lineTo(px, Y(peak))
    g.stroke()
  }
}
