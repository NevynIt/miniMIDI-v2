import { boards, microUSB } from './bench.mjs'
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
      b.features.includes('pc')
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
  if (b.board !== 'zero' || !['01', '02', '19'].includes(b.number)) return null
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
  if (b.board !== 'zero' || !['01', '02', '19'].includes(b.number)) return null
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

// Viewed from above with USB at the top. C to G spans six pitches across a 0.3-inch channel.
const left = ['5V', 'GND', '3V3', 'GP29', 'GP28', 'GP27', 'GP26', 'GP15', 'GP14']
const right = Array.from({ length: 9 }, (_, i) => 'GP' + i)
function contact(pin, perf) {
  const l = left.indexOf(pin),
    r = right.indexOf(pin)
  if (l < 0 && r < 0) throw Error('No side contact for ' + pin)
  return (l >= 0 ? (perf ? 'E' : 'A') : perf ? 'K' : 'J') + (2 + Math.max(l, r))
}
function sideView(perf, wires) {
  let s = text(24, 38, 'USB ↑', 17) + text(24, 64, perf ? 'E / K' : 'C / G', 14)
  s +=
    '<rect x="215" y="24" width="160" height="200" rx="8" fill="#204568"/><rect x="269" y="8" width="52" height="38" rx="5" fill="#96aeba"/>'
  for (const [i, pins] of [left, right].entries()) {
    for (const [row, pin] of pins.entries()) {
      const x = i ? 364 : 226,
        y = 43 + row * 20,
        c = wires.some((w) => w.from === pin) ? '#67edc8' : '#cad4d5'
      s +=
        dot(x, y, 6, c) +
        dot(x, y, 3, '#17324b') +
        text(i ? 388 : 202, y + 5, pin + ' · ' + contact(pin, perf), 14, '#17324b', i ? 'start' : 'end')
    }
  }
  for (let i = 0; i < 5; i++)
    s += dot(249 + i * 23, 203, 5, '#dda779') + dot(249 + i * 23, 203, 3, '#17324b')
  s +=
    text(295, 115, 'RP2040', 17, '#fff', 'middle') +
    text(295, 138, 'ZERO', 15, '#fff', 'middle') +
    text(295, 253, 'GP13   12   11   10   9   ·   leave open', 15, '#863d24', 'middle')
  return s
}
export function assembly(b, wires, base, sides = false) {
  const perf = base === 'perfboard'
  const notes = [],
    rows = [],
    direct = [],
    fixed = []
  // A PIO USB data pair cannot sit on shared terminal strips.
  const socket = sides && (perf || !b.fit.includes('host'))
  if (sides && !socket)
    notes.push(
      'Use the two side headers only. Leave GP9–GP13 and underside pads open. Keep GP14 and GP15 off the strips for the direct host pair.',
    )
  if (socket) {
    notes.push(
      perf
        ? 'Fit two 1×9 sockets on isolated pads E2–E10 and K2–K10. Leave F10–J10 clear. Solder from the socket pads to the outputs listed below.'
        : 'Use a 2.54 mm breadboard with a 7.62 mm centre gap. Seat two 1×9 rows in C2–C10 and G2–G10. Take jumpers from A and J on those rows. Check the six-pitch span first.',
    )
    notes.push(
      'USB faces row 1. Leave the five centre pins on the short edge absent or pointing out horizontally, clear of all contacts. Do not insert a downward third row into shared strips. If it is fitted, use the flying-lead plan.',
    )
  } else {
    notes.push(
      perf
        ? 'Secure each board on insulated supports beside the pad field. Use individual socket leads to the input pads. Leave USB and reset accessible.'
        : 'Place each module beside the breadboard on an insulated support. Use individual female jumpers to reach the terminal strips. Keep multi-row headers off shared contacts.',
    )
  }
  const groups = new Map()
  for (const w of wires) {
    if (w.to.includes('onboard') || w.to.startsWith('HAT ')) fixed.push(w)
    else if (
      !/^(GP\d+|BCM\d+|GND|3V3)$/.test(w.from) ||
      /host D|Host GND|External 0 V|Amp GND/.test(w.to)
    )
      direct.push(w)
    else {
      const match = w.to.match(/ · (P\d+|J\d+\.\d+)$/)
      const key = w.from + (match ? ' / ' + match[1] : '')
      if (!groups.has(key)) groups.set(key, [])
      groups.get(key).push(w)
    }
  }
  if (!wires.length)
    direct.push({
      from: microUSB(b.board) ? 'Micro-USB' : 'USB-C',
      to: 'Computer · data cable',
      kind: 'bus',
    })
  let row = socket ? 12 : 1
  for (const [key, leads] of groups) {
    const pin = leads[0].from
    let origin = socket ? contact(pin, perf) : key
    while (leads.length > 4) {
      const section = leads.splice(0, 3)
      section.push({ to: 'Continue to A' + (row + 1), kind: section[0].kind })
      section.forEach((lead, i) =>
        rows.push({ source: origin, input: 'A' + row, output: 'EDCB'[i] + row, lead, first: i === 0 }),
      )
      origin = 'B' + row++
    }
    const simple = socket && leads.length === 1 && !perf
    const input = simple ? '' : 'A' + row
    for (const [i, w] of leads.entries()) {
      const output = simple ? origin : 'EDCB'[i] + row
      rows.push({ source: origin, input, output, lead: w, first: i === 0 })
    }
    if (!simple) row++
  }
  if (rows.length)
    notes.push(
      perf
        ? 'Use isolated pads viewed from above. Solder an insulated link from A to each listed output on that row. Attach one lead per output. Check isolation to adjacent pads.'
        : 'A–E share one strip per numbered row. Insert the source once at A and take the listed outputs. Check continuity first. Keep clocks short.',
    )
  if (!rows.length && !socket)
    notes.push(
      perf
        ? 'Use the perfboard as a mechanical base. Secure the cables with ties through spare holes. Leave the copper isolated.'
        : 'No patch strips required. Clip the cables to the support and leave the contact strips empty.',
    )
  if (direct.some((w) => w.to === 'External 0 V'))
    notes.push(
      'Use a common ground junction. Return load current directly to the external supply. Run a separate ground lead from the junction to the processor.',
    )
  if (direct.length)
    notes.push(
      'Run direct cables and power leads outside the patch field. Keep USB data pairs together.',
    )
  if (fixed.length)
    notes.push('Onboard and HAT contacts stay in their sockets. No jumper wires for those signals.')
  if (b.fit.includes('peer'))
    notes.push(
      'Place the YD next to the WeAct. Keep both TDM directions short and share only ground between the supplies.',
    )
  let s = socket ? sideView(perf, wires) : '',
    y = socket ? 290 : 32
  s += text(
    18,
    y,
    b.number + '  /  ' + (perf ? 'Perfboard · isolated pads' : 'Breadboard · terminal strips'),
    18,
  )
  y += 35
  if (rows.length) {
    s +=
      text(18, y, 'SOURCE', 12) +
      text(161, y, 'IN', 12) +
      text(266, y, 'OUT', 12) +
      text(344, y, 'CONNECT TO', 12)
    for (const { source, input, output, lead, first } of rows) {
      const c = colors[lead.kind]
      y += 30
      s +=
        text(18, y, first ? source : '', 15, c) +
        text(161, y, input || 'direct', 14, c) +
        text(266, y, output, 14, c) +
        text(344, y, lead.to, 14, c)
      if (input) s += line(207, y - 5, 250, y - 5, c) + dot(207, y - 5, 5, c) + dot(250, y - 5, 5, c)
    }
    y += 32
  }
  for (const [label, links] of [
    ['DIRECT  /  BYPASS PATCH FIELD', direct],
    ['SEATED CONTACTS  /  NO JUMPERS', fixed],
  ]) {
    if (!links.length) continue
    s += text(18, y, label, 12)
    for (const w of links) {
      y += 27
      s +=
        text(
          18,
          y,
          socket && /^GP/.test(w.from) ? w.from + ' / ' + contact(w.from, perf) : w.from,
          14,
          colors[w.kind],
        ) + text(196, y, w.to, 14, colors[w.kind])
    }
    y += 32
  }
  notes.forEach((note) => {
    let chunk = ''
    for (const word of note.split(' ')) {
      if ((chunk + ' ' + word).length > 56) {
        s += text(18, y, chunk, 14)
        y += 21
        chunk = ''
      }
      chunk += (chunk ? ' ' : '') + word
    }
    s += text(18, y, chunk, 14)
    y += 28
  })
  return { image: svg(600, y, s, b.name + ' · ' + base), notes, rows, direct, fixed }
}
