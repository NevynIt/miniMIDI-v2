// Home fixtures use loose modules. No service links or installed panel are changed.
import { computers, extraRows, makeComputer } from './bench-zeroes.mjs'
import { readDesign, writeDesign, standardLibrary } from '../files.mjs'
import { portableDesign, firmwareInput } from '../model/hardware.mjs'

const common = 'firmware/breadboard-builds.md#L42-L51'
const panel = 'labs/environment/BENCH.md • labs/environment/r9g/pins.csv'
const old = 'labs/probe-hub/docs/bench-build.md#what-the-close-ups-show'
const dac = 'https://learn.adafruit.com/adafruit-i2s-stereo-decoder-uda1334a/pinouts'
const mic = 'https://invensense.tdk.com/wp-content/uploads/2015/02/INMP441.pdf#page=11'
const amp = 'https://learn.adafruit.com/adafruit-max98357-i2s-class-d-mono-amp/pinouts'
export const referenceBoards = {
  ...computers,
  zero: 'Waveshare RP2040-Zero',
  yd: 'YD-RP2040',
  weact: 'WeAct RP2350B',
}
export const boards = {
  ...referenceBoards,
  pico: 'Raspberry Pi Pico',
  pico2: 'Raspberry Pi Pico 2',
  z2350: 'Waveshare RP2350-Zero',
}
export const microUSB = (board) => board === 'pico' || board === 'pico2'
export const parts = {
  keys: '2 × momentary NO button',
  key: '1 × momentary NO button',
  dial: '1 × quadrature encoder',
  oled: '0.96″ I²C OLED',
  card: '3.3 V SPI reader + microSD',
  line: '1334 line DAC',
  speaker: 'MAX98357A + passive speaker',
  mic: '1 × I²S mic',
  stereo: '2 × I²S mic',
  usb: 'USB sound card + powered hub',
  peer: 'YD-RP2040 · Charlie role',
  host: 'Powered USB host socket + 2 × 22 Ω',
}
export const advice = {
  keys: 'Enable 3.3 V input pull-ups. Poll active-low switches with debounce. Use opposite contact groups on each switch. Disable UART on these pins.',
  key: 'Enable the input pull-up and debounce the switch to ground. Disable UART on this pin.',
  dial: 'Use the two phase contacts with internal pull-ups and the common contact to ground. Identify A, B and common by continuity. Ignore the push contacts. Reverse phases if the count runs backwards.',
  oled: 'Confirm the four labels. Expect 7-bit 0x3C from the strap. Start at 100 kHz with pull-ups to 3.3 V. Confirm the actual controller with a test pattern.',
  card: 'Match CLK, DI, DO and CS on the socket. Check the regulator budget and use a spare card. Start with a read-only mount and also try an empty socket.',
  line: 'Use BCLK on the nine-pin row. Leave SCLK, 3Vo and the mode row open on the matching 1334. Verify VIN marking 3–5 V before connecting. Feed the jack to an active line input. Start muted and test left then right.',
  speaker:
    'Verify a moving-coil speaker of at least 4 Ω and its rating. Use the two speaker terminals only. Neither goes to ground or a line input. Leave GAIN and SD at the fitted module defaults. Start with quiet mono on both slots.',
  mic: 'Confirm an INMP441-compatible pinout. L/R low selects left. Use one 100 kΩ pull-down on SD and 100 nF at VDD if absent. Capture to memory first with monitoring muted.',
  stereo:
    'Need two good INMP441-type mics. Test each microphone alone. Join SD only after confirming inactive-slot high impedance and opposite L/R straps. Fit one 100 kΩ SD pull-down and 100 nF per mic if absent.',
  usb: 'Use the card on the hub. Check stereo OUT at 48 kHz, 16 bits. Keep local I²S disabled. The R112 streaming tests used a separate system build.',
  peer: 'USB to the same PC first. Join grounds, keep positive rails separate. A drives BCLK, FS and GP4. C drives GP5. Keep outputs high-Z until discovery, schedule and writer leases. No slots assigned.',
  host: 'Conditional build. Confirm a real host socket with the correct USB role and a current-limited, protected 5 V feed. A bare USB-C test board is insufficient. Place one 22 Ω resistor per signal near the MCU. Keep the pair short, matched and off the contact strips. Try a single controller before a powered hub.',
}
// Name, processor, installed extras, rack starting point and the intended first trial.
const rows = [
  [
    'Two-key remote',
    'zero',
    'keys',
    'seq',
    'Use one key for play or stop and one for tap tempo. Check two independent press and release events.',
  ],
  [
    'Pocket piano',
    'zero',
    'line',
    'piano',
    'Send MIDI from the computer and play a stereo piano through powered monitors.',
  ],
  [
    'Cable only',
    'zero',
    '',
    'filter',
    'Filter notes between two music apps over the native USB device. Start with a loop-free host route.',
  ],
  [
    'One-tap clock',
    'zero',
    'key',
    'seq',
    'Tap quarter notes and compare the estimated tempo with a metronome.',
  ],
  [
    'Transpose dial',
    'zero',
    'dial',
    'transpose',
    'Transpose a phrase one semitone per detent. Check both directions.',
  ],
  ['MIDI window', 'zero', 'oled', 'filter', 'Show the last note and velocity on the small screen.'],
  [
    'Pocket arpeggiator',
    'zero',
    'keys dial',
    'arp',
    'Latch a chord, change the rate and stop it without hanging notes.',
  ],
  [
    'Step viewer',
    'zero',
    'keys oled',
    'seq',
    'Step through a pattern and show the current step on the OLED.',
  ],
  [
    'Preset reader',
    'zero',
    'card',
    'piano',
    'Browse a small patch bank from the computer. Check the fallback with the card removed.',
  ],
  [
    'Mini practice amp',
    'zero',
    'speaker',
    'bass',
    'Play a bass note from the computer on one small speaker.',
  ],
  [
    'Tap sensor',
    'zero',
    'mic',
    'filter',
    'Count transients from one mic. Test the resulting note filter with synthetic MIDI.',
  ],
  [
    'Patch selector',
    'yd',
    'dial oled',
    'piano',
    'Scroll presets with the encoder and display the active one.',
  ],
  [
    'Delay switch',
    'yd',
    'keys line',
    'piano echo',
    'Audition dry and delayed piano and use a second key for tap time.',
  ],
  [
    'Room dial',
    'zero',
    'dial line',
    'flute room',
    'Adjust the room level while playing the flute over USB MIDI.',
  ],
  [
    'WeAct line check',
    'weact',
    'line',
    'chime',
    'Exercise the independent GP22 stereo feed with a bell sound.',
  ],
  [
    'WeAct note display',
    'weact',
    'oled',
    'filter',
    'Show the incoming note on the local OLED. Leave the audio clocks and SPI port idle.',
  ],
  [
    'USB studio',
    'weact',
    'host usb',
    'piano',
    'Use the black hub and USB sound card for stereo playback. Leave GP18–22 unused.',
  ],
  [
    'Stereo taps',
    'weact',
    'stereo',
    'filter',
    'Compare the timing of taps at two microphones on one shared data line.',
  ],
  [
    'Buttons and piano',
    'zero',
    'keys line',
    'piano seq',
    'Combine the first two builds. Start the sequence and tap a new tempo.',
  ],
  [
    'Step box',
    'zero',
    'keys dial oled line',
    'bass seq',
    'Select a note with the dial, advance one step and audition the bass line.',
  ],
  [
    'Card player',
    'yd',
    'card oled line',
    'piano seq',
    'Read a short phrase from microSD, show its name and play to line out.',
  ],
  [
    'Clip recorder',
    'yd',
    'card mic keys',
    'seq',
    'Arm and stop a mono recording. Inspect the saved clip on a computer.',
  ],
  [
    'Desk microphone',
    'zero',
    'mic line',
    'flute room',
    'Check capture and line playback independently before trying a monitored effect.',
  ],
  [
    'Stereo field kit',
    'weact',
    'stereo card oled',
    'seq',
    'Meter two channels, then check a short stereo file on a spare card.',
  ],
  [
    'APC sound box',
    'weact',
    'host line',
    'piano apc',
    'Connect APC Key 25 to the prepared host port and route the local instrument to line out.',
  ],
  [
    'Controller bridge',
    'zero',
    'host oled',
    'bridge',
    'Forward controller notes to the computer and show traffic. For two downstream devices add a powered hub.',
  ],
  [
    'Two-computer pair',
    'weact',
    'peer',
    'bridge',
    'Prove the two directions with a single PC first. Review upstream isolation and grounding before using separate computers.',
  ],
  [
    'Split piano',
    'weact',
    'peer line',
    'piano',
    'Let Charlie render a second part and return it to Alpha for stereo playback.',
  ],
  [
    'Sequencer and voice',
    'weact',
    'peer oled card speaker',
    'bass seq',
    'Keep display and card work on Alpha. Request a bass voice on Charlie and monitor on the local speaker.',
  ],
  [
    'Stereo effects lab',
    'weact',
    'peer stereo line oled card',
    'flute room',
    'Capture on Alpha, process a return on Charlie and monitor via the line DAC. Prove capture and return separately.',
  ],
]
export const builds = [...rows, ...extraRows].map(([name, board, options, rack, trial], i) => {
  const fit = options ? options.split(' ') : []
  const has = (k) => fit.includes(k)
  const tokens = rack.split(' ')
  const sound = tokens.find((x) => ['flute', 'chime', 'piano', 'bass'].includes(x))
  const goals = [...(sound ? ['synth'] : []), ...tokens.filter((k) => ['seq', 'bridge'].includes(k))]
  if (!goals.length) goals.push('monitor')
  const music = {
    sounds: sound ? ['sound.' + sound] : [],
    effects: tokens.filter((x) => ['room', 'echo'].includes(x)),
    midi: tokens.filter((x) => ['arp', 'transpose', 'filter'].includes(x)),
    surfaces: tokens.filter((k) => ['apc', 'apcMk2', 'lcd'].includes(k)),
  }
  const number = String(i + 1).padStart(2, '0')
  const features = [
    ...(!computers[board] || has('pc') ? ['pc'] : []),
    ...(has('hat') ? ['screen', 'stick'] : []),
    ...goals,
    ...Object.entries({
      host: 'host',
      usb: 'usb',
      peer: 'tdm',
      line: 'dac',
      speaker: 'audio',
      oled: 'screen',
      card: 'sd',
      mic: 'mic',
      stereo: 'mic',
    })
      .filter(([k]) => has(k))
      .map(([, v]) => v),
  ]
  const level =
    i < 2
      ? 'Start here'
      : i < 16
        ? 'Simple'
        : has('peer')
          ? 'Two processors'
          : has('host')
            ? 'USB host'
            : 'Expanded'
  const linux = board === 'linux' || board === 'linux2'
  return {
    number,
    name,
    board,
    fit,
    trial,
    level: computers[board] ? (linux ? 'Linux' : 'Microcontroller') : level,
    linux,
    music,
    goals,
    features,
    code: 'bench' + number,
  }
})
const gp = (n) => 'GP' + n
const profile = (id, name, source, ports = [], type = 'peripheral') => ({
  kind: 'hardware-profile',
  version: 1,
  id,
  name,
  source,
  type,
  revision: 1,
  ports,
})
const terminal = (id) => ({ id, bus: 'gpio', role: 'device', signals: ['data'] })
const ground = 'GND'
export const baseNote =
  'Power off to rewire. Use native USB for power and data. Connect common ground first. Keep 3.3 V rails local. Verify labels.'
export const supplyNote =
  'Use a separate protected 5 V supply with its return bonded to main GND. Never link external +5 V to USB VBUS or a processor supply pin. Keep signal drivers off while either side is unpowered.'
let library
export async function makeBench(b, sides = false, { boardLive = false } = {}) {
  if (sides && b.board !== 'zero') throw Error('Side headers require an RP2040-Zero')
  const profiles = structuredClone(await (library ??= standardLibrary()))
  if (computers[b.board]) return makeComputer(b, profiles, parts, advice, boardLive)
  const a = b.board === 'weact'
  const has = (k) => b.fit.includes(k)
  const localLine = has('line') && b.board === 'zero'
  const notes = [baseNote]
  const connector = microUSB(b.board) ? 'Micro-USB' : 'USB-C'
  if (b.reference)
    notes.push(
      'Use the ' +
        boards[b.board] +
        ' signal map and a ' +
        connector +
        ' data cable. Check the board definition, flash size and drivers before use.',
    )
  if (sides) {
    notes.push(
      'RP2040-Zero · use only the two long rows. Leave GP9–GP13 and the underside pads open. Verify the selected GPIOs in the driver before use.',
    )
    if (has('dial')) notes.push('Poll the two encoder GPIOs separately. They are not consecutive.')
  }
  if (a && (has('line') || has('speaker') || has('stereo') || has('card')))
    notes.push(
      'Separate build only. R9 had GP19 high and no card reply. Keep the installed audio and SPI wiring inactive.',
    )
  if (localLine)
    notes.push(
      'Use Zero 3V3 for DAC VIN only on a module rated for 3–5 V. Check regulator headroom. Keep the 5 V pin disconnected.',
    )
  if (!localLine && ['line', 'speaker', 'host'].some(has)) notes.push(supplyNote)
  notes.push(...b.fit.map((k) => advice[k]))
  if (['line', 'speaker', 'mic', 'stereo'].some(has))
    notes.push(
      'Use standard I²S at 48 kHz with two 32-bit slots and one 3.072 MHz clock source. Keep clocks short and separate from any TDM clock pair.',
    )
  const bom = [
    boards[b.board],
    ...b.fit.map((k) => parts[k]),
    (has('peer') ? '2 × ' : '1 × ') + 'USB data cable',
  ]
  if (b.fit.length) bom.push('Insulated jumpers and sockets as needed')
  if (!localLine && ['line', 'speaker', 'host'].some(has)) bom.push('Protected regulated 5 V supply')
  if (has('mic') || has('stereo'))
    bom.push('Check fitted parts · 100 kΩ × 1 and 100 nF × ' + (has('stereo') ? 2 : 1))
  if (b.reference && has('host') && !has('usb')) bom.push('USB MIDI controller')
  const wires = []
  const wire = (from, to, kind = 'signal') => wires.push({ from, to, kind })
  const gnd = (to) => wire(ground, to, 'ground')
  const vcc = (to) => wire('3V3', to, 'supply')
  const five = (to) => wire('External +5 V', to, 'supply')
  if (!localLine && ['line', 'speaker', 'host'].some(has)) gnd('External 0 V')
  const d = {
    kind: 'hardware-design',
    version: 1,
    name: b.number + ' · ' + b.name,
    primary: 'main',
    components: [],
    buses: [],
    connections: [],
    groups: [],
    assembly: [],
    locks: [],
  }
  function add(id, p, extra = {}) {
    if (!profiles.some((q) => q.id === p.id)) profiles.push(p)
    d.components.push({ id, profile: p.id, revision: p.revision, ...extra })
  }
  const ref = (id) => profiles.find((p) => p.id === id)
  const source = a ? panel : common
  const native = { sda: [gp(a ? 36 : 6)], scl: [gp(a ? 37 : 7)] }
  const board = profile(
    sides ? 'bench_zero_sides' : 'bench_' + b.board,
    boards[b.board] + (sides ? ' · side headers' : ''),
    sides ? 'https://files.waveshare.com/upload/4/4c/RP2040_Zero.pdf' : source,
    [{ id: a ? 'i2c0' : 'i2c1', bus: 'i2c', role: 'controller', native }],
    'board',
  )
  board.usb = { add: { native: ['device'], pio: ['host'] } }
  const w = (board.wiring = {
    pins: (a
      ? [4, 5, 8, 9, 10, 11, 12, 13, 16, 17, 18, 19, 20, 21, 22, 36, 37]
      : sides
        ? [0, 1, 2, 3, 4, 5, 6, 7, 8, 14, 15, 26, 27, 28, 29]
        : Array.from({ length: 16 }, (_, i) => i)
    ).map(gp),
    reserved: [],
    routes: [],
  })
  // Keep the processor profile identical in each recipe for that board.
  if (sides) w.terminals = [0, 1, 8, 14, 29].map(gp)
  else if (!a) w.terminals = [0, 1, 8, 9, 13].map(gp)
  else w.terminals = ['GP21']
  const audio = { bclk: gp(a ? 18 : sides ? 26 : 10), lrclk: gp(a ? 19 : sides ? 27 : 11) }
  const playback = gp(a ? 22 : sides ? 28 : 12)
  const spi = { sck: gp(a ? 10 : 2), mosi: gp(a ? 11 : 3), miso: gp(a ? 12 : 4), cs: gp(a ? 13 : 5) }
  w.routes.push({ id: 'sd', bus: 'spi', mode: 'native', resource: a ? 'spi1' : 'spi0', pins: spi })
  const i2s = (id, pins) => w.routes.push({ id, bus: 'i2s', mode: 'pio', resource: id, pins })
  i2s('micClock', audio)
  i2s('play', { ...audio, din: playback })
  if (a) {
    i2s('amp', { ...audio, din: 'GP20' })
    w.routes.push(...ref('weactR9').wiring.routes)
  }
  add('main', board)
  const usb = (id) =>
    add(id + 'Device', ref('usbDevice'), {
      usb: { processor: id, controller: 'native', connector },
    })
  usb('main')
  function link(component, port, type, pins, bus = component + '_' + port, extra = {}) {
    if (!d.buses.some((x) => x.id === bus)) d.buses.push({ id: bus, type, controller: 'main' })
    d.connections.push({ id: component + '_' + port, bus, component, port, pins, ...extra })
  }
  function control(id, name, signals) {
    add(id, profile('bench_' + id, name, common, Object.keys(signals).map(terminal)))
    for (const [port, n] of Object.entries(signals)) {
      link(id, port, 'gpio', { data: gp(n) })
      wire(gp(n), name + ' · ' + port, 'input')
    }
    gnd(name + ' · common')
  }
  if (has('keys') || has('key')) control('button1', 'Button 1', { contact: 0 })
  if (has('keys')) control('button2', 'Button 2', { contact: 1 })
  if (has('dial')) control('encoder', 'Encoder', { A: 8, B: sides ? 14 : 9 })
  if (has('oled')) {
    const pins = { sda: native.sda[0], scl: native.scl[0] }
    add(
      'oled',
      profile('bench_oled', 'OLED · verify 0x3C', old, [
        { id: 'display', bus: 'i2c', role: 'device', address: { fixed: 60 } },
      ]),
    )
    link('oled', 'display', 'i2c', pins)
    wire(pins.sda, 'OLED SDA', 'bus')
    wire(pins.scl, 'OLED SCL')
    gnd('OLED GND')
    vcc('OLED VCC')
  }
  if (has('card')) {
    add('card', ref('sd'))
    link('card', 'card', 'spi', spi)
    wire(spi.sck, 'Card CLK')
    wire(spi.mosi, 'Card DI / MOSI')
    wire(spi.miso, 'Card DO / MISO', 'input')
    wire(spi.cs, 'Card CS')
    gnd('Card GND')
    vcc('Card 3V3')
  }
  if (has('line') || has('speaker')) {
    const sp = has('speaker'),
      id = sp ? 'speaker' : 'line',
      label = sp ? 'Amp' : 'DAC'
    const pins = { ...audio, din: a && sp ? 'GP20' : playback }
    add(
      id,
      profile('bench_' + id, sp ? 'MAX98357A' : '1334 line out', sp ? amp : dac, [
        { id: 'playback', bus: 'i2s', role: 'sink', signals: Object.keys(pins) },
      ]),
    )
    link(id, 'playback', 'i2s', pins, 'localAudio')
    wire(audio.bclk, label + ' BCLK')
    wire(audio.lrclk, label + (sp ? ' LRC' : ' WSEL'))
    wire(pins.din, label + ' DIN')
    gnd(label + ' GND')
    if (localLine) vcc(label + ' VIN')
    else five(label + ' VIN')
    if (sp) {
      wire('Amp +', 'Speaker +', 'analog')
      wire('Amp −', 'Speaker −', 'analog')
    }
  }
  if (has('mic') || has('stereo')) {
    // The mic consumes clocks. Its shared SD line is a separate MCU input, never a DAC sink.
    const count = has('stereo') ? 2 : 1
    const name = count === 2 ? 'Stereo mic pair' : 'Left mic'
    add(
      'capture',
      profile('bench_mic' + count, name, mic, [
        { id: 'clocks', bus: 'i2s', role: 'sink', signals: ['bclk', 'lrclk'] },
        terminal('sdInput'),
      ]),
    )
    link('capture', 'clocks', 'i2s', audio, 'localAudio')
    const rx = gp(a ? 21 : sides ? 29 : 13)
    link('capture', 'sdInput', 'gpio', { data: rx })
    for (let i = 1; i <= count; i++) {
      const m = 'Mic ' + i + ' '
      wire(audio.bclk, m + 'SCK')
      wire(audio.lrclk, m + 'WS')
      wire(rx, m + 'SD', 'input')
      gnd(m + 'GND')
      vcc(m + 'VDD')
      if (i === 1) gnd(m + 'L/R')
      else vcc(m + 'L/R')
    }
  }
  if (has('host')) {
    const dp = gp(a ? 16 : 14),
      dm = gp(a ? 17 : 15)
    add('host', ref('usbHost'), {
      usb: {
        processor: 'main',
        controller: 'pio',
        pins: { dp, dm },
        connector: 'USB-A',
        power: 'Protected external supply only. Check socket and isolation first.',
      },
    })
    wire(dp, '22 Ω → host D+', 'bus')
    wire(dm, '22 Ω → host D−', 'bus')
    gnd('Host GND')
    five('Host VBUS via limiter')
    if (has('usb')) wire('Host USB-A', 'Hub → USB audio', 'bus')
    else if (b.reference) wire('Host USB-A', 'USB MIDI controller', 'bus')
  }
  if (has('peer')) {
    const c = structuredClone(ref('ydR9'))
    c.id = 'bench_charlie'
    c.usb = { add: { native: ['device'] } }
    add('charlie', c)
    usb('charlie')
    gnd('C GND')
    for (const r of ref('weactR9').wiring.routes) {
      const port = r.id === 'send' ? 'receive' : 'send'
      link('charlie', port, 'tdm', r.pins, 'tdmBus', { clock: 'follower', peerPins: r.peerPins })
    }
    for (const [n, s] of [
      [8, 'BCLK'],
      [9, 'FS'],
      [4, 'A to C'],
      [5, 'C to A'],
    ])
      wire(gp(n), 'C GP' + n + ' · ' + s, n === 5 ? 'input' : 'signal')
  }
  const scope =
    'The browser tests a local rack with synthetic notes. Physical I/O and additional CPUs require separate firmware.'
  d.extensions = {
    bench: { version: 1, number: b.number, trial: b.trial, bom, wires, notes, scope },
    boardGuide: { review: [...notes], ...(has('peer') ? { transport: advice.peer } : {}) },
  }
  const design = portableDesign(d, profiles, {})
  const file = await writeDesign(design)
  const check = firmwareInput(await readDesign(file))
  return { design, file, check }
}
