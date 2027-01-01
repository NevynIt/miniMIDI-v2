import { standardLibrary, readDesign, writeDesign } from '../files.mjs'
import { portableDesign, firmwareInput } from '../model/hardware.mjs'
import {
  boardLiveTarget,
  pairType,
  items,
  coverage,
  missing,
  notes,
  labels,
  references,
} from './match.mjs'
import { addP4 } from './esp.mjs'
import { addPanel } from './panel.mjs'
import { addSensors } from './sensors.mjs'

const sdk = 'https://github.com/raspberrypi/pico-sdk/blob/master/src/boards/include/boards/'
const sdkBoard = {
  zero: 'waveshare_rp2040_zero',
  zeroM: 'waveshare_rp2040_zero',
  z2350: 'waveshare_rp2350_zero',
  z2350M: 'waveshare_rp2350_zero',
  xiao: 'seeed_xiao_rp2350',
  strip: 'seeed_xiao_rp2350',
  pads: 'seeed_xiao_rp2350',
}
const hosts = {
  zeroHost: 14,
  xHost: 0,
  usbA: 12,
  usbC: 12,
  feather: 16,
  hat: 28,
  pi2350: 28,
  pi2040: 6,
  fruit: 1,
}
const source = {
  hat: 'https://files.waveshare.com/wiki/RP2350-PiZero/RP2350-PiZero.pdf',
  pi2350: 'https://files.waveshare.com/wiki/RP2350-PiZero/RP2350-PiZero.pdf',
  pi2040: 'https://files.waveshare.com/wiki/RP2040-PiZero/RP2040-PiZero-Schematic.pdf',
  usbA: 'https://files.waveshare.com/wiki/RP2350-USB-A/RP2350-USB-A.pdf',
  usbC: 'https://github.com/waveshareteam/RP2350-USB-C/blob/main/hardware/schematics/RP2350-USB-C.pdf',
  feather: 'https://learn.adafruit.com/adafruit-feather-rp2040-with-usb-type-a-host/pinouts',
  fruit: sdk + 'adafruit_fruit_jam.h',
  geek: 'https://files.waveshare.com/wiki/RP2350-GEEK/RP2350-GEEK.pdf',
  qt: 'https://github.com/adafruit/circuitpython/blob/main/ports/raspberrypi/boards/adafruit_qtpy_rp2040/pins.c',
}
const gp = (n) => 'GP' + n
const profile = (id, name, source, type = 'peripheral', ports = []) => ({
  id,
  name,
  source,
  type,
  ports,
  kind: 'hardware-profile',
  version: 1,
  revision: 1,
})
function include(profiles, p) {
  const previous = profiles.find((q) => q.id === p.id)
  if (!previous) profiles.push(p)
  return previous ?? p
}
function component(d, id, p, fields = {}) {
  d.components.push({ id, profile: p.id, revision: p.revision, ...fields })
}
function link(d, processor, type, component, port, pins) {
  const id = component + '_' + port
  d.buses.push({ id, type, controller: processor })
  d.connections.push({ id, bus: id, component, port, pins })
}
function wiring(board, pins) {
  const w = (board.wiring ??= { pins: [], reserved: [], routes: [] })
  w.pins = [...new Set([...w.pins, ...pins])]
  return w
}
function gpio(board, ...pins) {
  const w = wiring(board, pins)
  w.terminals = [...new Set([...(w.terminals ?? []), ...pins])]
}
const terminal = (id) => ({ id, bus: 'gpio', role: 'device', signals: ['data'] })
function addTouch(d, profiles, board, id, kind) {
  const pads = kind === 'pads',
    flex = kind === 'flex'
  const address = pads ? 0x5a : flex ? 0x48 : 0x20
  const source = pads
    ? 'https://learn.adafruit.com/adafruit-mpr121-12-key-capacitive-touch-sensor-breakout-tutorial?view=all'
    : 'https://learn.bela.io/using-trill/all-about-i2c/'
  const part = include(
    profiles,
    profile(
      'guideSensor' + address,
      pads ? 'MPR121' : flex ? 'Trill Flex' : 'Trill Bar',
      source,
      'peripheral',
      [{ id: 'touch', bus: 'i2c', role: 'device', address: { fixed: address } }],
    ),
  )
  const bus = board.ports.find((p) => p.bus === 'i2c' && p.role === 'controller')
  component(d, id + 'Touch', part)
  link(d, id, 'i2c', id + 'Touch', 'touch', { sda: bus.native.sda[0], scl: bus.native.scl[0] })
}
function addFruit(d, profiles, board, id) {
  const pins = { bclk: 'GP26', lrclk: 'GP27', din: 'GP24' }
  const w = wiring(board, Object.values(pins))
  if (!w.routes.some((r) => r.id === 'dac'))
    w.routes.push({ id: 'dac', bus: 'i2s', mode: 'pio', resource: 'audio', pins })
  gpio(board, 'GP25', 'GP11')
  const part = include(
    profiles,
    profile('guideFruitAudio', 'TLV320DAC3100 playback', source.fruit, 'peripheral', [
      { id: 'playback', bus: 'i2s', role: 'sink', signals: Object.keys(pins) },
      terminal('mclk'),
    ]),
  )
  component(d, id + 'DAC', part)
  link(d, id, 'i2s', id + 'DAC', 'playback', { ...pins })
  link(d, id, 'gpio', id + 'DAC', 'mclk', { data: 'GP25' })
  const power = include(
    profiles,
    profile('guideFruitPower', 'Hub 5 V enable', source.fruit, 'peripheral', [terminal('enable')]),
  )
  component(d, id + 'Power', power)
  link(d, id, 'gpio', id + 'Power', 'enable', { data: 'GP11' })
}
function addCard(d, profiles, board, id, start, cs) {
  const pins = { sck: gp(start), mosi: gp(start + 1), miso: gp(start + 2), cs: gp(cs) }
  const w = wiring(board, Object.values(pins))
  if (!w.routes.some((r) => r.id === 'card'))
    w.routes.push({ id: 'card', bus: 'spi', mode: 'native', resource: 'spi0', pins })
  component(
    d,
    id + 'SD',
    profiles.find((p) => p.id === 'sd'),
  )
  link(d, id, 'spi', id + 'SD', 'card', { ...pins })
}
function addGeek(d, profiles, board, id) {
  const pins = { sck: 'GP10', mosi: 'GP11', cs: 'GP9' }
  const w = wiring(board, Object.values(pins))
  if (!w.routes.length) w.routes.push({ id: 'lcd', bus: 'spi', mode: 'native', resource: 'spi1', pins })
  const extra = { dc: 'GP8', reset: 'GP12', backlight: 'GP25' }
  gpio(board, ...Object.values(extra))
  const part = include(
    profiles,
    profile('guideGeekLCD', 'GEEK LCD', source.geek, 'peripheral', [
      { id: 'screen', bus: 'spi', role: 'device', signals: Object.keys(pins) },
      ...Object.keys(extra).map(terminal),
    ]),
  )
  component(d, id + 'LCD', part)
  link(d, id, 'spi', id + 'LCD', 'screen', { ...pins })
  for (const [port, data] of Object.entries(extra)) link(d, id, 'gpio', id + 'LCD', port, { data })
}
async function reference(code) {
  const url = new URL('../designs/' + references[code] + '.yaml', import.meta.url)
  if (url.protocol === 'file:') {
    const { readFile } = await import('node:fs/promises')
    return readDesign(new Blob([await readFile(url)]))
  }
  const response = await fetch(url)
  if (!response.ok) throw Error('Missing reference ' + code)
  return readDesign(await response.blob())
}
const stock = { alpha: 'weactR9', charlie: 'ydR9', pico: 'pico', picoH: 'pico', pico2: 'pico2' }
function addTeensy(d, profiles, board, id) {
  const source =
    'https://github.com/PaulStoffregen/cores/blob/master/teensy4/core_pins.h • https://github.com/PaulStoffregen/SdFat/blob/master/src/SdCard/SdioTeensy.cpp'
  const pins = { clk: 'D44', cmd: 'D45', d0: 'D43', d1: 'D42', d2: 'D47', d3: 'D46' }
  if (!board.wiring) {
    board.source += ' • https://www.pjrc.com/teensy/td_libs_Wire.html'
    board.ports.push({
      id: 'wire',
      bus: 'i2c',
      role: 'controller',
      native: { sda: ['D18'], scl: ['D19'] },
    })
    const w = wiring(board, ['D18', 'D19', ...Object.values(pins)])
    w.routes.push({ id: 'sd', bus: 'sdio', mode: 'native', resource: 'usdhc1', pins })
  }
  const sd = include(
    profiles,
    profile('guideTeensySD', 'Teensy microSD', source, 'peripheral', [
      { id: 'card', bus: 'sdio', role: 'device', signals: Object.keys(pins) },
    ]),
  )
  component(d, id + 'SD', sd)
  link(d, id, 'sdio', id + 'SD', 'card', { ...pins })
}
function moduleBoard(d, profiles, id, code) {
  const product = items.get(code)
  const preset = stock[code]
  const first = d.connections.length
  const board = preset
    ? profiles.find((p) => p.id === preset)
    : include(
        profiles,
        profile(
          'guide_' + code,
          product.name,
          sdkBoard[code] ? sdk + sdkBoard[code] + '.h' : (source[code] ?? product.url),
          'board',
        ),
      )
  component(d, id, board)
  if (code === 'teensy') addTeensy(d, profiles, board, id)
  if (code === 'linux' && !board.wiring) {
    board.source += ' • https://www.raspberrypi.com/documentation/computers/raspberry-pi.html'
    board.ports.push({
      id: 'i2c1',
      bus: 'i2c',
      role: 'controller',
      native: { sda: ['BCM2'], scl: ['BCM3'] },
    })
    wiring(board, ['BCM2', 'BCM3'])
  }
  if (['tab', 'nano'].includes(code)) addP4(d, profiles, board, id, code)
  if (
    [
      'zero',
      'zeroM',
      'z2350',
      'z2350M',
      'plus2040',
      'plus2350',
      'picoW',
      'pico2W',
      'zeroHost',
      'x2040',
      'xplus',
    ].includes(code) &&
    !board.wiring
  ) {
    const xiao = code.startsWith('x')
    const pins = xiao
      ? [26, 27, 28, 29, 6, 7, 0, 1, 2, 4, 3].map(gp)
      : Array.from({ length: 16 }, (_, i) => gp(i))
    const w = wiring(board, pins)
    if (xiao)
      board.extensions = { xiao: { pinout: Object.fromEntries(pins.map((pin, i) => ['D' + i, pin])) } }
    w.terminals = [...pins]
    w.routes.push(
      {
        id: 'sd',
        bus: 'spi',
        mode: 'native',
        resource: 'spi0',
        pins: { sck: 'GP2', mosi: 'GP3', miso: 'GP4' },
      },
      {
        id: 'dac',
        bus: 'i2s',
        mode: 'pio',
        resource: 'audio',
        pins: xiao
          ? { bclk: 'GP26', lrclk: 'GP27', din: 'GP28' }
          : { bclk: 'GP10', lrclk: 'GP11', din: 'GP12' },
      },
    )
    board.ports.push({
      id: 'i2c1',
      bus: 'i2c',
      role: 'controller',
      native: { sda: ['GP6'], scl: ['GP7'] },
    })
  }
  if (['xiao', 'pads', 'strip', 'xHost'].includes(code)) addSensors(d, profiles, board, id, 'xiao')
  if (sdkBoard[code] || code === 'qt') {
    const n = code === 'qt' ? 22 : 6
    const native = { sda: [gp(n)], scl: [gp(n + 1)] }
    if (!board.ports.length) board.ports.push({ id: 'i2c1', bus: 'i2c', role: 'controller', native })
    wiring(board, [gp(n), gp(n + 1)])
    if (sdkBoard[code]) wiring(board, ['GP0', 'GP1'])
    if (['pads', 'strip', 'qt'].includes(code)) addTouch(d, profiles, board, id, code)
  }
  if (!preset && product.features.includes('pc')) {
    board.usb = { add: { native: ['device'], ...(hosts[code] !== undefined && { pio: ['host'] }) } }
  }
  if (board.usb?.add?.native?.includes('device')) {
    component(
      d,
      id + 'Device',
      profiles.find((p) => p.id === 'usbDevice'),
      {
        usb: {
          processor: id,
          controller: 'native',
          ...(!preset && {
            connector:
              code === 'geek'
                ? 'USB-A plug'
                : ['picoW', 'pico2W', 'teensy'].includes(code)
                  ? 'Micro-USB'
                  : 'USB-C',
          }),
        },
      },
    )
  }
  if (hosts[code] !== undefined) {
    const n = hosts[code]
    wiring(board, [gp(n), gp(n + 1)])
    component(
      d,
      id + 'Host',
      profiles.find((p) => p.id === 'usbHost'),
      {
        usb: {
          processor: id,
          controller: 'pio',
          pins: { dp: gp(n), dm: gp(n + 1) },
          connector:
            code === 'fruit'
              ? 'Onboard hub'
              : ['usbA', 'feather', 'zeroHost', 'xHost'].includes(code)
                ? 'USB-A'
                : 'USB-C',
          power:
            {
              usbC: 'Shared VSYS. Check CC and bias. Use a single suitable supply.',
              usbA: 'Check VSYS and R13 before host use.',
              hat: 'Shared VBUS. Check CC, cable and current path.',
              pi2350: 'Shared VBUS. Check CC, cable and current path.',
              feather: 'Verify switched 5 V boost and load.',
              fruit: 'Check GP11 host supply control and combined hub load.',
            }[code] ?? 'Verify host VBUS supply, current and isolation before use.',
        },
      },
    )
  }
  if (['hat', 'round', 'pi2350', 'linux2'].includes(code)) addPanel(d, profiles, board, id, code)
  if (['oled', 'display', 'sense', 'esp'].includes(code)) addSensors(d, profiles, board, id, code)
  if (code === 'fruit') addFruit(d, profiles, board, id)
  if (code === 'geek') addGeek(d, profiles, board, id)
  if (code === 'geek' || code === 'fruit')
    addCard(d, profiles, board, id, code === 'fruit' ? 34 : 18, code === 'fruit' ? 39 : 23)
  if (code === 'pi2040') addCard(d, profiles, board, id, 18, 21)
  if (['teensy', 'fruit', 'geek', 'pi2040'].includes(code)) {
    for (const c of d.connections.slice(first))
      for (const signal of Object.keys(c.pins)) d.locks.push({ connection: c.id, signal })
  }
  return board
}
export function problem(rows) {
  if (!rows.length) return 'Choose a board or kit below.'
  if (
    rows.some((r) => !items.has(r.code) || !Number.isInteger(r.qty) || r.qty < 1 || r.qty > 10) ||
    rows.length > 2
  )
    return 'Choose up to two products, one to ten of each.'
  if (rows.some((r) => references[r.code]) && (rows.length > 1 || rows[0].qty > 1))
    return 'Open a complete reference on its own. Add extra parts inside Hardware Designer.'
  if (rows.some((r) => r.code === 'flex' && r.qty !== 1)) return 'Use one Flex per controller.'
  if (
    rows.some((r) => r.code === 'flex') &&
    !rows.some((r) => ['xiao', 'zero', 'zeroM', 'z2350', 'z2350M'].includes(r.code))
  )
    return 'Add a bare XIAO RP2350 or a Zero module for the Flex sensor.'
  return ''
}
let library
export async function makeDesign(rows, wants = [], mount = 'Separate boards') {
  const reason = problem(rows)
  if (reason) throw Error(reason)
  const codes = rows.flatMap(({ code, qty }) =>
    Array(qty)
      .fill(code)
      .flatMap((c) => (c === 'duo' ? ['xiao', 'xiao'] : c === 'flex' ? [] : [c])),
  )
  const name = rows
    .map(({ code, qty }) => (qty > 1 ? qty + ' × ' : '') + items.get(code).name)
    .join(' + ')
  const guide = {
    version: 1,
    mount,
    requested: wants.map((k) => labels[k]),
    missing: missing(rows, wants).map((k) => labels[k]),
    parts: rows.map(({ code, qty }) => ({
      code,
      qty,
      name: items.get(code).name,
      source: items.get(code).url,
      scope: items.get(code).note,
    })),
    review: notes(rows, wants),
  }
  if (codes[0] === 'usbC' && boardLiveTarget(rows, wants)) {
    // Reuse only the Board Live wiring. Keep the user's own goals, parts,
    // mounting preference and rack instead of importing a preset.
    const { builds, makeBench } = await import('./bench.mjs')
    const fixture = builds.find(
      (b) => b.board === 'usbC' && b.fit.includes('host') && b.fit.includes('usb'),
    )
    const { design } = await makeBench(fixture, false, { boardLive: true })
    design.name = name
    guide.review = [...new Set([...guide.review, ...design.extensions.boardGuide.review])]
    design.extensions.boardGuide = guide
    delete design.extensions.bench
    const file = await writeDesign(design)
    return { design, file, check: firmwareInput(await readDesign(file)) }
  }
  const profiles = structuredClone(
    await (library ??= standardLibrary().catch((e) => {
      library = null
      throw e
    })),
  )
  const pair = pairType(rows)
  if (pair === 'r9') codes.sort()
  const d = references[codes[0]]
    ? await reference(codes[0])
    : {
        kind: 'hardware-design',
        version: 1,
        name,
        primary: 'm1',
        components: [],
        buses: [],
        connections: [],
        groups: [],
        assembly: [],
        locks: [],
      }
  if (!references[codes[0]]) {
    const boards = codes.map((code, i) => moduleBoard(d, profiles, 'm' + (i + 1), code))
    if (rows.some((r) => r.code === 'flex')) addTouch(d, profiles, boards[0], 'm1', 'flex')
    if (pair === 'r9') {
      const wired = await reference('wired')
      const bus = wired.buses.find((b) => b.type === 'tdm')
      d.buses.push({ ...bus, controller: 'm1' })
      for (const link of wired.connections.filter((c) => c.bus === bus.id))
        d.connections.push({ ...link, component: 'm2' })
      guide.transport =
        'Wired R9 · Alpha supplies GP8 BCLK and GP9 FS. GP4 carries Alpha to Charlie, GP5 the return. Check jumpers.'
    } else if (pair === 'breadboard') {
      // Use the breadboard fixture only on the two Pico profiles it describes.
      const peer = structuredClone(boards[1])
      peer.id = 'guidePeer_' + peer.id
      peer.name += ' · TDM follower'
      peer.source += ' • firmware/breadboard-builds.md#L114'
      peer.ports.push({ id: 'link', bus: 'tdm', role: 'peer', signals: ['bclk', 'fs', 'data'] })
      profiles.push(peer)
      d.components.find((c) => c.id === 'm2').profile = peer.id
      d.buses.push({ id: 'audio', type: 'tdm', controller: 'm1' })
      d.connections.push({
        id: 'link',
        bus: 'audio',
        component: 'm2',
        port: 'link',
        pins: { bclk: 'GP10', fs: 'GP11', data: 'GP12' },
        peerPins: { bclk: 'GP10', fs: 'GP11', data: 'GP13' },
        clock: 'follower',
      })
      guide.transport =
        'Breadboard fixture · shared ground, GP10 BCLK, GP11 FS. One data lane from m1 GP12 to m2 GP13. No return lane.'
    } else if (codes.length > 1)
      guide.transport =
        'Inter-board connection unassigned. Use an approved TDM profile. No slots or transmitter permissions allocated.'
  }
  if (codes[0] === 'wired')
    guide.transport = 'Wired R9 · Alpha supplies BCLK and FS. Two data lanes. Verify jumpers.'
  d.extensions = { ...d.extensions, boardGuide: guide }
  const design = portableDesign(d, profiles, {})
  const file = await writeDesign(design)
  const check = firmwareInput(await readDesign(file))
  if (check.hardware.processors.length !== coverage(rows).cpus) throw Error('Processor count mismatch')
  return { design, file, check }
}
