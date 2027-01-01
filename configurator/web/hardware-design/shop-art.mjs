// Original component illustrations for browsing. Wiring drawings use the exported signal list.
const rect = (x, y, w, h, r, c) =>
  `<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="${r}" fill="${c}"/>`
const dot = (x, y, r, c) => `<circle cx="${x}" cy="${y}" r="${r}" fill="${c}"/>`
const words = (x, y, t, size = 9) =>
  `<text x="${x}" y="${y}" font-family="monospace" font-size="${size}" font-weight="bold" fill="#fff" text-anchor="middle">${t}</text>`
const repeat = (n, fn) => Array.from({ length: n }, (_, i) => fn(i)).join('')
const ink = '#152336',
  gold = '#ffd581',
  silver = '#d9e3eb',
  mint = '#5cf2c8'
const jack = (x, y) =>
  rect(x, y, 22, 17, 3, '#96acbd') + rect(x, y, 22, 13, 3, silver) + rect(x + 3, y + 1, 16, 3, 1, ink)
const ring = (x, y) => dot(x, y, 2.4, gold) + dot(x, y, 1.3, ink)
const pcb = (w, h, c) => rect(0, 4, w, h, 7, ink) + rect(0, 0, w, h, 7, c)
const chip = (x, y) =>
  `<g transform="translate(${x} ${y}) rotate(45)">` +
  repeat(
    4,
    (i) =>
      `<g transform="rotate(${i * 90})">` +
      repeat(8, (j) => rect(-11 + j * 3, -16, 1.6, 6, 0, silver)) +
      '</g>',
  ) +
  rect(-14, -14, 28, 28, 2, ink) +
  dot(-10, -10, 1.5, silver) +
  '</g>'
const boardStyle = {
  pico: [56, 126, '#23845c', 'PICO', 20],
  pico2: [56, 126, '#21684e', 'PICO 2', 20],
  z2350: [68, 84, '#1c478e', '2350', 9],
  zero: [68, 84, '#2060aa', '2040', 9],
  yd: [57, 124, '#303f52', 'YD 2040', 20],
  weact: [112, 110, '#263947', '2350B', 15],
  usbC: [68, 105, '#225bae', '2350', 12],
  pi2040: [138, 66, '#215895', '2040', 20],
  pi2350: [138, 66, '#204677', '2350', 20],
  linux: [138, 66, '#248368', 'ZERO', 20],
  linux2: [138, 66, '#14634e', 'ZERO 2 W', 20],
}
function pcbArt(key, x, y, scale) {
  const [w, h, c, label, count] = boardStyle[key]
  const wide = w > 120
  let s = pcb(w, h, c)
  if (wide) {
    s +=
      repeat(20, (i) => ring(14 + i * 5.8, 6) + ring(14 + i * 5.8, 12)) +
      rect(0, 24, 17, 27, 2, silver) +
      jack(75, 53) +
      jack(105, 53) +
      chip(47, 39) +
      words(96, 36, label, 10)
    s += rect(76, 42, 12, 5, 1, ink) + rect(94, 42, 6, 5, 1, gold)
  } else {
    s += repeat(count, (i) => {
      const y = 6 + ((h - 12) * i) / (count - 1)
      return ring(6, y) + ring(w - 6, y) + (key === 'weact' ? ring(12, y) + ring(w - 12, y) : '')
    })
    if (key === 'zero' || key === 'z2350') s += repeat(5, (i) => ring(15 + i * 9.5, h - 6))
    s += jack(w / 2 - 11, -5) + chip(w / 2, h * 0.51) + words(w / 2, h * 0.51 + 5, label, 7)
    for (const a of [w / 2 - 14, w / 2 + 14])
      s += rect(a - 5, 14, 10, 9, 1, silver) + dot(a, 18, 3, ink)
    s += rect(w / 2 - 12, h - 21, 13, 9, 1, ink) + rect(w / 2 + 5, h - 21, 6, 9, 1, gold)
    if (key === 'usbC') s += jack(w / 2 - 11, h - 11)
  }
  return `<g transform="translate(${x} ${y}) rotate(-9) scale(${scale}) translate(${-w / 2} ${-h / 2})">${s}</g>`
}
function accessory(k) {
  const base = pcb(60, 40, '#286583')
  const pads = repeat(7, (i) => ring(i * 8 + 6, 5))
  switch (k) {
    case 'key':
    case 'keys':
      return repeat(k === 'key' ? 1 : 2, (i) => {
        const x = k === 'key' ? 30 : 14 + i * 32
        return (
          rect(x - 13, 8, 26, 28, 4, ink) +
          rect(x - 13, 6, 26, 25, 4, silver) +
          dot(x, 19, 10, ink) +
          dot(x, 17, 8, i ? mint : '#ff8056')
        )
      })
    case 'dial':
      return (
        dot(30, 22, 21, ink) +
        dot(30, 19, 19, '#405369') +
        dot(30, 19, 15, ink) +
        rect(29, 2, 3, 12, 1, gold)
      )
    case 'line':
    case 'speaker':
      return (
        pcb(60, 40, '#794599') +
        pads +
        rect(9, 14, 16, 16, 1, ink) +
        rect(38, 12, 16, 29, 2, ink) +
        (k === 'line'
          ? dot(46, 39, 7, silver) + dot(46, 39, 4, ink)
          : rect(34, 24, 23, 16, 2, mint) + dot(40, 32, 4, ink) + dot(51, 32, 4, ink))
      )
    case 'hat':
      return (
        base +
        rect(14, 4, 33, 32, 3, ink) +
        rect(17, 7, 27, 26, 2, '#0f988e') +
        dot(7, 20, 6, silver) +
        dot(7, 20, 4, ink) +
        repeat(3, (i) => dot(53, 10 + 10 * i, 3.5, gold)) +
        repeat(5, (i) => rect(20 + 4.5 * i, 15 + (i % 3) * 3, 3, 8, 1, mint))
      )
    case 'oled':
      return (
        base +
        rect(4, 4, 52, 32, 3, ink) +
        repeat(8, (i) => {
          const h = [8, 18, 10, 24, 7, 14, 4, 10][i]
          return rect(8 + i * 6, 31 - h, 3, h, 1, i < 5 ? mint : gold)
        })
      )
    case 'mic':
    case 'stereo':
      return repeat(k === 'mic' ? 1 : 2, (i) => {
        const x = k === 'mic' ? 30 : 14 + 32 * i
        return (
          dot(x, 20, 16, ink) +
          dot(x, 19, 14, '#384054') +
          rect(x - 8, 11, 16, 15, 2, gold) +
          dot(x, 18, 3, ink)
        )
      })
    case 'card':
      return rect(14, 0, 32, 42, 3, ink) + rect(14, 19, 32, 18, 0, '#e56b40') + words(30, 31, 'SD')
    case 'apc':
      return (
        rect(0, 0, 60, 40, 4, ink) +
        repeat(15, (i) =>
          rect(5 + (i % 5) * 11, 5 + Math.floor(i / 5) * 10, 7, 7, 1, [gold, mint, silver][i % 3]),
        )
      )
    case 'peer':
      return pcbArt('yd', 30, 20, 0.46)
    case 'usb':
    case 'host':
    case 'hub':
      return (
        rect(3, 8, 53, 27, 4, ink) +
        rect(0, 11, 21, 21, 2, silver) +
        rect(3, 14, 15, 14, 1, '#306992') +
        words(38, 24, k.toUpperCase())
      )
    default:
      return (
        '<path d="M12 5V20 Q12 48 45 26V9" stroke="#1b374a" fill="none" stroke-width="6"/>' +
        jack(1, -5) +
        jack(34, -5)
      )
  }
}
export function illustration(b) {
  const parts = b.fit.filter((k) => !['pc', 'external'].includes(k))
  if (!parts.length) parts.push('cable')
  const step = parts.length > 3 ? 48 : 58
  const columns = parts.length > 3 ? 2 : 1,
    lines = Math.ceil(parts.length / columns)
  let image = pcbArt(
    b.board,
    columns === 2 ? 102 : 120,
    104,
    ['zero', 'z2350'].includes(b.board) ? 1.5 : ['yd', 'pico', 'pico2'].includes(b.board) ? 1.12 : 1.15,
  )
  parts.forEach((k, i) => {
    const x = columns === 2 ? 230 + (i % 2) * 71 : 274
    const y = 104 + (Math.floor(i / columns) - (lines - 1) / 2) * step
    image += `<g transform="translate(${x} ${y}) rotate(6) scale(${columns === 2 ? 0.86 : 1}) translate(-30 -20)">${accessory(k)}</g>`
  })
  return `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 360 204" aria-hidden="true">${image}</svg>`
}

// Each sheet holds nine landscape covers in build-number order.
// Inset the viewport slightly to hide seams at fractional pixel sizes.
export function musicCover(b) {
  const i = Number(b.number) - 1
  const scene = document.createElement('span')
  scene.className = 'scene'
  const pos = [0.6, 50, 99.4]
  scene.style.backgroundImage = 'url("covers/music-' + (1 + Math.floor(i / 9)) + '.webp")'
  scene.style.backgroundPosition = pos[i % 3] + '% ' + pos[Math.floor(i / 3) % 3] + '%'
  scene.style.backgroundSize = '308% 308%'
  return scene
}

export function partIcon(key) {
  const board = key === 'peer' ? 'yd' : key
  const shape = Object.hasOwn(boardStyle, board)
    ? pcbArt(board, 36, 36, 58 / Math.max(...boardStyle[board].slice(0, 2)))
    : '<g transform="translate(6 16)">' + accessory(key) + '</g>'
  return '<svg viewBox="0 0 72 72" aria-hidden="true">' + shape + '</svg>'
}
