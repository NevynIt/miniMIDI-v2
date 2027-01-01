import { boards } from './bench.mjs'
const colors = {
  signal: '#087662',
  input: '#7548af',
  bus: '#006595',
  supply: '#bb4420',
  ground: '#344758',
  analog: '#93501c',
}
const escape = (s) => s.replaceAll('&', '&amp;').replaceAll('<', '&lt;')
const text = (x, y, s, size = 14, fill = '#193143', anchor = 'start') =>
  `<text x="${x}" y="${y}" font-size="${size}" fill="${fill}" text-anchor="${anchor}">${escape(s)}</text>`
const dot = (x, y, r, c) => `<circle cx="${x}" cy="${y}" r="${r}" fill="${c}"/>`
const line = (x, y, x2, y2, c) => `<path d="M${x} ${y} L${x2} ${y2}" stroke="${c}" stroke-width="3"/>`
const svg = (w, h, s, title) =>
  `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ${w} ${h}" width="${w}" height="${h}" role="img" aria-label="${escape(title)}" font-family="system-ui,sans-serif" font-weight="550"><rect width="100%" height="100%" fill="#f3f8f7" rx="14"/>${s}</svg>`
export function drawing(b, wires) {
  const n = wires.length
  let s =
    text(19, 28, b.number + '   /   ' + boards[b.board], 16) +
    text(
      523,
      28,
      b.number <= '30'
        ? 'USB device → PC'
        : b.fit.includes('pc')
          ? b.fit.includes('host')
            ? 'Device + host'
            : 'USB device → PC'
          : 'USB host',
      13,
      '#086f62',
      'end',
    )
  if (!n) return svg(540, 92, s + text(19, 64, 'Use a USB data cable. No header wires.'), b.name)
  s += text(19, 58, 'PIN OR RAIL', 11) + text(263, 58, 'DESTINATION', 11)
  for (const [i, w] of wires.entries()) {
    const y = 81 + 26 * i,
      c = colors[w.kind]
    const arrow = { input: '←', bus: '↔', ground: '–' }[w.kind] || '→'
    s +=
      text(19, y + 5, w.from, 14, c) +
      line(142, y, 201, y, c) +
      dot(142, y, 4, c) +
      text(207, y + 5, arrow, 17, c) +
      text(263, y + 5, w.to) +
      text(522, y + 5, String(i + 1), 11, '#627480', 'end')
  }
  return svg(540, 80 + 26 * n, s, b.number + ' ' + b.name + ' • signal map')
}
// Jumper landing points. No module dimensions, package mirroring or header order inferred.
export function landing(b, wires) {
  if (!['01', '02', '19'].includes(b.number)) return null
  const a = b.fit.includes('keys'),
    d = b.fit.includes('line')
  const rows = []
  if (a)
    rows.push(
      [2, 0, 'GP0', 'Button 1 · contact'],
      [3, 0, 'GND', 'Button 1 · common'],
      [5, 0, 'GP1', 'Button 2 · contact'],
      [6, 0, 'GND', 'Button 2 · common'],
    )
  if (d)
    rows.push(
      [5, 1, 'GP10', 'DAC BCLK'],
      [6, 1, 'GP12', 'DAC DIN'],
      [7, 1, 'GP11', 'DAC WSEL'],
      [8, 1, 'GND', 'DAC GND'],
      [10, 1, '3V3', 'DAC VIN'],
    )
  if (rows.length !== wires.length) throw Error('Missing landing')
  let s =
    text(20, 29, '2.54 mm   /   top view', 16) +
    text(732, 29, 'Separate rows  ·  no links across E–F', 13, '#087662', 'end')
  const x = (i) => 245 + i * 25 + (i >= 5 ? 38 : 0)
  const y = (i) => 59 + i * 25
  for (let j = 0; j < 10; j++) {
    s += text(x(j), 60, 'ABCDEFGHIJ'[j], 12, '#60777c', 'middle')
    for (let i = 1; i <= 10; i++) s += dot(x(j), y(i), 4, '#c4d6d4')
  }
  for (let i = 1; i <= 10; i++) s += text(376, y(i) + 4, String(i), 12, '#60777c', 'middle')
  const list = []
  for (const [i, col, from, to] of rows) {
    const wire = wires.find((w) => w.from === from && w.to === to)
    if (!wire) throw Error('Incorrect landing ' + from)
    const c = colors[wire.kind],
      left = x(col * 5),
      right = x(col * 5 + 4),
      h = y(i)
    const pair = (col ? 'F' : 'A') + i + '–' + (col ? 'J' : 'E') + i
    list.push({ pair, from, to })
    s += line(left, h, right, h, c) + dot(left, h, 6, c) + dot(right, h, 6, c)
    s += text(
      col ? 528 : 223,
      h + 4,
      from + '  /  ' + to.replace(' · contact', '').replace(' · common', ' return'),
      13,
      c,
      col ? 'start' : 'end',
    )
  }
  s +=
    text(20, 350, 'A or F  ·  Zero lead', 14) +
    text(731, 350, 'E or J  ·  lead to part', 14, '#193143', 'end')
  const note =
    'Optional patch board. Keep the modules off the strips and use short leads. On a breadboard each coloured row is already joined. On isolated-pad perfboard add one insulated link per coloured row. Split the single Zero ground at a common terminal. Leave all grey holes open.'
  return { image: svg(750, 370, s, b.name + ' • patch board'), list, note }
}

// Front, USB at top. Coordinates follow R9g Probe column 29..35, row 1..9,
// translated to E2..K10. This is a new socket for a separate, loose Zero.
export function carrier(b, wires) {
  if (!['01', '02', '19'].includes(b.number)) return null
  const keys = b.fit.includes('keys'),
    lineOut = b.fit.includes('line')
  const coords = { GP0: 'K2', GP1: 'K3', GND: 'E3', '3V3': 'E4', GP10: 'I10', GP11: 'H10', GP12: 'G10' }
  const dest = {
    'Button 1 · contact': 'N4',
    'Button 1 · common': 'O4',
    'Button 2 · contact': 'N7',
    'Button 2 · common': 'O7',
    'DAC GND': 'E14',
    'DAC VIN': 'F14',
    'DAC DIN': 'G14',
    'DAC WSEL': 'H14',
    'DAC BCLK': 'I14',
  }
  const labels = 'ABCDEFGHIJKLMNOP'
  const point = (id) => [44 + labels.indexOf(id[0]) * 26, 74 + (Number(id.slice(1)) - 1) * 26]
  let s =
    text(20, 25, b.number + '   /   Zero carrier', 17) +
    text(851, 25, 'Isolated pads  ·  16 × 15 holes  ·  2.54 mm pitch', 14, '#087662', 'end')
  s += '<rect x="26" y="54" width="428" height="403" rx="8" fill="#d9eae7"/>'
  for (const col of labels) {
    s += text(point(col + 1)[0], 49, col, 11, '#3e5b61', 'middle')
    for (let i = 1; i <= 15; i++) s += dot(...point(col + i), 3, '#9bbab7')
  }
  for (let i = 1; i <= 15; i++) s += text(21, point('A' + i)[1] + 4, String(i), 11, '#3e5b61', 'end')
  s +=
    '<rect x="135" y="84" width="182" height="239" rx="8" fill="#1e3e52"/><rect x="192" y="61" width="68" height="48" rx="5" fill="#bacbd5"/>'
  s +=
    text(226, 90, 'USB-C', 12, '#173846', 'middle') +
    text(226, 184, 'RP2040', 15, 'white', 'middle') +
    text(226, 203, 'Zero', 15, 'white', 'middle')
  for (let i = 2; i <= 10; i++) for (const col of ['E', 'K']) s += dot(...point(col + i), 6, '#a5bac7')
  for (const col of 'FGHIJ') s += dot(...point(col + 10), 6, '#a5bac7')
  if (keys)
    for (const i of [4, 7])
      s += text(
        point('N' + i)[0] + 13,
        point('N' + i)[1] + 25,
        i === 4 ? 'S1' : 'S2',
        13,
        '#152e3b',
        'middle',
      )
  if (lineOut) s += text(200, 443, 'J1  ·  DAC leads', 13, '#152e3b', 'middle')
  s += text(477, 64, 'ZERO', 12) + text(589, 64, 'PAD PAIR', 12) + text(722, 64, 'CABLE TO', 12)
  const links = []
  for (const [i, w] of wires.entries()) {
    const a = coords[w.from],
      z = dest[w.to],
      c = colors[w.kind],
      h = 93 + 27 * i
    if (!a || !z) throw Error('Missing socket pad')
    const [x, y] = point(a),
      [u, v] = point(z)
    const bends = {
      N4: [
        [345, y],
        [345, v],
      ],
      N7: [
        [331, y],
        [331, v],
      ],
      O4: [
        [110, y],
        [110, 69],
        [408, 69],
      ],
      O7: [
        [110, y],
        [110, 69],
        [408, 69],
      ],
      E14: [
        [87, y],
        [87, v],
      ],
      F14: [
        [107, y],
        [107, 383],
        [u, 383],
      ],
    }
    const path = [[x, y], ...(bends[z] || []), [u, v]].map((p) => p.join(',')).join(' ')
    s +=
      '<polyline points="' +
      path +
      '" stroke="' +
      c +
      '" stroke-width="3.6" fill="none" stroke-linejoin="round"/>'
    for (const [xx, yy] of [
      [x, y],
      [u, v],
    ])
      s += dot(xx, yy, 8, 'white') + dot(xx, yy, 6, c)
    const label = w.to.replace('Button 1 · ', 'S1 ').replace('Button 2 · ', 'S2 ')
    s += text(477, h, w.from, 14, c) + text(589, h, a + ' → ' + z) + text(722, h, label)
    links.push([a, z, w.from, w.to])
  }
  s += text(477, 357, 'Component side  ·  USB at the top', 15)
  const instructions = [
    'Use two 1×9 sockets and one 1×5 bottom row.',
    'Check the fit before soldering. Use insulated',
    'wire on the back. Mirror the view when flipping.',
    'Only coloured endpoints connect. Leave 5V open.',
  ]
  for (const [i, t] of instructions.entries()) s += text(477, 382 + 20 * i, t, 13)
  return { image: svg(875, 480, s, b.name + ' • socket carrier'), links }
}
