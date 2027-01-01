import { items } from './match.mjs'
import { boards } from './bench.mjs'
import { computers } from './bench-zeroes.mjs'

const adafruit = (name, cents, id) => ({ name, cents, url: 'https://www.adafruit.com/product/' + id })
const references = {
  linux: adafruit('Raspberry Pi Zero v1.3', 1000, 2885),
  linux2: items.get('linux2').parts[0],
  weact: {
    name: 'WeAct RP2350B · 2025 reference',
    cents: 421,
    url: 'https://www.cnx-software.com/2025/02/03/tiny-weact-rp2350b-core-board-exposes-all-48-i-os-from-the-raspberry-pi-rp2350b-microcontroller/',
  },
  yd: {
    name: 'YD-RP2040 · wholesale range, high end',
    cents: 179,
    url: 'https://www.jh-electronica.com/yd-rp2040-416mb-raspberry-pi-core-board.shtml',
  },
  hat: items.get('hat').parts[1],
  dial: adafruit('Rotary encoder', 450, 377),
  oled: adafruit('0.96″ OLED · check address strap', 1750, 326),
  key: adafruit('6 mm switches · pack of 20', 250, 367),
  card: adafruit('3 V microSD reader', 350, 4682),
  speaker: adafruit('MAX98357A amplifier', 595, 3006),
  line: adafruit('UDA1334A line DAC', 695, 3678),
  usb: adafruit('USB sound adapter', 495, 1475),
  mic: {
    name: 'INMP441 module · single listing',
    cents: 1223,
    url: 'https://www.ebay.com/itm/336922615332',
  },
}
export const money = (cents) => '$' + (cents / 100).toFixed(2)
export const limits =
  'USD reference prices · 1 Jan 2027. Subtotals cover linked items only. Allow extra for mounting, headers, cables, power, passives, tax and delivery. Check variants and availability.'
export function estimate(b) {
  const product = items.get(b.board)
  const main = references[b.board] ?? {
    name: boards[b.board],
    cents: Math.round(product.price * 100),
    url: product.url,
  }
  const lines = [{ ...main, icon: b.board }],
    extra = []
  const has = (k) => b.fit.includes(k)
  for (const key of b.fit) {
    if (key === 'card') {
      extra.push('microSD media')
      if (computers[b.board]) continue
    }
    const p = references[{ keys: 'key', peer: 'yd', stereo: 'mic' }[key] || key]
    if (p)
      lines.push({
        ...p,
        icon: key,
        ...(key === 'stereo' ? { name: '2 × ' + p.name, cents: p.cents * 2 } : {}),
      })
  }
  if (has('speaker')) extra.push('speaker')
  if (has('apc')) extra.push('APC Key 25 mk2')
  if (has('external') || (has('host') && !has('usb') && !has('apc'))) extra.push('USB MIDI instrument')
  if (has('host') && !computers[b.board]) extra.push('protected host socket')
  if (has('hub') || b.number === '17') extra.push('hub')
  return { lines, extra, total: lines.reduce((sum, p) => sum + p.cents, 0), board: main.cents }
}
