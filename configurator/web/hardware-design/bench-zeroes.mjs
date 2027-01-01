// Fixed connector roles per build. A native host and a native device never share a socket.
import { addPanel } from './panel.mjs'
import { portableDesign, firmwareInput } from '../model/hardware.mjs'
import { readDesign, writeDesign } from '../files.mjs'
export const computers = {
  usbC: 'Waveshare RP2350-USB-C',
  pi2040: 'Waveshare RP2040-PiZero',
  linux: 'Raspberry Pi Zero',
  linux2: 'Raspberry Pi Zero 2 W',
  pi2350: 'Waveshare RP2350-PiZero',
}
const linuxSource =
  'labs/probe-hub/r162/WIRING.md • https://www.raspberrypi.com/documentation/computers/zero.html'
const sources = {
  usbC: 'https://github.com/waveshareteam/RP2350-USB-C/blob/main/hardware/schematics/RP2350-USB-C.pdf • labs/apc-emulator/usb-host/README.md',
  pi2040:
    'https://files.waveshare.com/wiki/RP2040-PiZero/RP2040-PiZero-Schematic.pdf • labs/mmedia/r146/README.md',
  pi2350: 'https://files.waveshare.com/wiki/RP2350-PiZero/RP2350-PiZero.pdf',
  linux: linuxSource,
  linux2: linuxSource,
}
// The ordering is part of the published URL and file contract. Append only.
export const extraRows = [
  [
    'USB note filter',
    'usbC',
    'pc',
    'filter',
    'Route notes through two applications on one computer. Verify releases with a held chord.',
  ],
  [
    'Pocket USB bridge',
    'usbC',
    'pc host',
    'bridge',
    'Forward a USB keyboard to the computer and check the return path without MIDI echo.',
  ],
  [
    'APC without a computer',
    'usbC',
    'host hub apc usb',
    'apcMk2 piano',
    'Play a local piano from APC Key 25 mk2 through the USB sound card. This follows the standalone APC wiring.',
  ],
  [
    'Two-instrument router',
    'usbC',
    'host hub apc external',
    'apcMk2 bridge',
    'Send APC notes to a second USB MIDI instrument. Listen at the instrument and check that Stop clears held notes.',
  ],
  [
    'Pocket song library',
    'pi2040',
    'pc card',
    'seq',
    'Keep short sequences on microSD and send them to a computer instrument over USB MIDI.',
  ],
  [
    'OLED phrase counter',
    'pi2040',
    'pc card oled',
    'seq',
    'Display the current bar and beat while playing a short phrase from the card.',
  ],
  [
    'Small SD piano',
    'pi2040',
    'pc card line',
    'piano',
    'Play notes from the computer through the purple line DAC. Compare an internal sound with a short clip read from the card.',
  ],
  [
    'MIDI take recorder',
    'pi2040',
    'pc card host',
    'bridge seq',
    'Monitor an external controller on the computer and plan a MIDI take on the card. Test forwarding before storage.',
  ],
  [
    'Linux MIDI gadget',
    'linux',
    'pc card',
    'arp',
    'Use the original Zero as a USB MIDI gadget. Transform a chord into an arpeggio and route it back to the computer.',
  ],
  [
    'Keyboard event monitor',
    'linux',
    'host card oled',
    'filter',
    'View incoming keys and velocity from a USB controller. Keep the original Zero headless apart from the OLED.',
  ],
  [
    'Linux line synth',
    'linux',
    'pc card line',
    'flute room',
    'Play a flute from a DAW through the I²S line output. Keep the USB socket in gadget mode.',
  ],
  [
    'Small LCD player',
    'linux',
    'host card hat usb',
    'lcd piano seq',
    'Select a short pattern using the HAT and play it through a USB audio adapter. Start with one voice on the original Zero.',
  ],
  [
    'USB rehearsal station',
    'linux2',
    'host card hub apc usb',
    'apcMk2 bass seq',
    'Rehearse a bass part with APC and USB audio. Use a phone on the local network for an optional display.',
  ],
  [
    'Two-key USB looper',
    'linux2',
    'pc card keys oled',
    'seq',
    'Use two switches for record and stop with the OLED showing the bar. Send the resulting MIDI loop to the computer.',
  ],
  [
    'Room dial on Linux',
    'linux2',
    'host card line dial',
    'flute room',
    'Play the controller through I²S and adjust reverb with a rotary encoder. Reserve the USB port for the keyboard.',
  ],
  [
    'LCD performance console',
    'linux2',
    'host card hat hub apc usb',
    'apcMk2 piano room',
    'Use the HAT for local navigation, APC for playing and a USB sound card for monitoring. Compare the same song with build 43.',
  ],
  [
    'Next bridge',
    'pi2350',
    'pc card host',
    'bridge',
    'Compare routing with build 38. Keep the microSD slot available for saved routes. Verify both USB roles before adding a panel.',
  ],
  [
    'Headless stereo player',
    'pi2350',
    'pc card oled line',
    'chime seq',
    'Play a stored pattern through the line DAC and show the current step on an OLED. Verify each bus separately.',
  ],
  [
    'LCD pocket sequencer',
    'pi2350',
    'pc card hat',
    'lcd seq',
    'Use the HAT keys and joystick to edit a step sequence. Send notes to a computer instrument over the native port.',
  ],
  [
    'LCD and APC workstation',
    'pi2350',
    'pc card hat host hub apc usb',
    'apcMk2 piano seq',
    'Combine the controls, card and controller with USB audio. Validate each first. Fall back to computer audio if the PIO host cannot stream.',
  ],
]
const profile = (id, name, source, ports = [], type = 'peripheral') => ({
  kind: 'hardware-profile',
  version: 1,
  id,
  name,
  source,
  ports,
  type,
  revision: 1,
})
const gpio = (id) => ({ id, bus: 'gpio', role: 'device', signals: ['data'] })
const rpContacts = { GP4: 8, GP5: 10, GP12: 21, GP13: 33, GP14: 7 }
const bcmContacts = { BCM2: 3, BCM3: 5, BCM17: 11, BCM22: 15, BCM18: 12, BCM19: 35, BCM21: 40 }
export async function makeComputer(b, profiles, parts, advice, boardLive = false) {
  const kind = b.board,
    has = (k) => b.fit.includes(k)
  const linux = b.linux,
    c = kind === 'usbC',
    rp2 = kind === 'pi2040'
  const hat = has('hat'),
    dev = has('pc'),
    host = has('host')
  if ((linux && dev === host) || (hat && (rp2 || c || has('line'))))
    throw Error('Unsupported port combination')
  const source = sources[kind],
    name = computers[kind]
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
  const bom = [name]
  const notes = [],
    wires = []
  const wire = (from, to, kind = 'signal') => wires.push({ from, to, kind })
  const pinSet = new Set(),
    terminals = new Set()
  const add = (id, p, extra = {}) => {
    if (!profiles.some((q) => q.id === p.id)) profiles.push(p)
    d.components.push({ id, profile: p.id, revision: p.revision, ...extra })
  }
  const ref = (id) => profiles.find((p) => p.id === id)
  const board = profile('bench_' + kind + (hat ? '_hat' : ''), name, source, [], 'board')
  const w = (board.wiring = { pins: [], reserved: [], routes: [] })
  const controller = linux ? 'Micro-USB OTG' : c ? 'USB-C 6' : rp2 ? 'USB-C J1' : 'USB-C J4'
  board.usb = {
    add: { native: linux || c ? ['device', 'host'] : ['device'], ...(!linux && { pio: ['host'] }) },
  }
  const performance = boardLive && c && !dev && host && has('usb')
  if (performance) {
    board.revision = 2
    board.usb.add.pio = ['device', 'host']
    pinSet.add('GP16')
    w.reserved.push('GP16')
  }
  add('main', board)
  if (performance) {
    add('computer', ref('usbDevice'), {
      usb: {
        processor: 'main',
        controller: 'pio',
        connector: 'USB-C 9',
        pins: { dp: 'GP12', dm: 'GP13' },
      },
    })
    wire('GP12', 'Port 9 D+ · onboard', 'bus')
    wire('GP13', 'Port 9 D− · onboard', 'bus')
    wire('Port 9', 'Optional PC · Board Live', 'bus')
    notes.push(
      'Board Live uses PIO USB on GP12 D+ and GP13 D−. GP16 drives the status light. Program through port 6 before attaching the hub. Use one supply path.',
    )
  }
  const connect = (component, port, type, pins, mode, resource, fixed = false) => {
    const id = component + '_' + port
    d.buses.push({ id, type, controller: 'main' })
    d.connections.push({ id, bus: id, component, port, pins: { ...pins } })
    if (mode) w.routes.push({ id, bus: type, mode, resource, pins: { ...pins } })
    for (const [signal, pin] of Object.entries(pins)) {
      pinSet.add(pin)
      if (type === 'gpio') terminals.add(pin)
      if (fixed) d.locks.push({ connection: id, signal })
    }
  }
  const header = linux ? 'P' : rp2 ? 'J4.' : 'J5.'
  function external(pin, label, dir) {
    const contact = (linux ? bcmContacts : rpContacts)[pin]
    if (!contact) throw Error('Unknown header signal ' + pin)
    wire(pin, label + ' · ' + header + contact, dir)
  }
  if (dev) {
    add('pc', ref('usbDevice'), {
      usb: { processor: 'main', controller: 'native', connector: controller },
    })
    wire(
      linux ? 'OTG data' : c ? 'Port 6' : rp2 ? 'J1 native' : 'J4 native',
      'Computer · USB MIDI',
      'bus',
    )
    bom.push(linux ? 'Micro-USB data cable' : 'USB-C data cable')
  }
  if (linux) {
    notes.push(
      dev
        ? 'Use the USB data socket as a MIDI gadget. PWR IN has no data. Check the upstream power budget and use one supply path.'
        : 'Use the USB data socket as host with an OTG adapter. Power the Pi via PWR IN. Keep upstream power out of the hub cable.',
    )
    if (host) {
      bom.push('5 V Pi supply + OTG adapter')
      wire('PWR IN', '5 V Pi supply', 'supply')
    }
    notes.push(
      'Boot from microSD with a compatible Linux image. Configure ALSA MIDI and the selected USB role. BCM numbers identify GPIOs. P numbers are header contacts.',
    )
    if (has('line') || has('oled') || hat) bom.push('40-pin header if missing')
  } else if (c) {
    notes.push(
      'Assumes Waveshare SKU 34641. Native port 6 is beside the buttons. The sockets share VSYS. Use a single suitable supply and avoid power backfeed.',
    )
    if (performance) {
      bom.push('USB-C data cable')
      notes.push(
        'Connect port 9 to the PC for Board Live. Standalone operation can use power alone on port 9.',
      )
    } else if (!dev) {
      wire('Port 9', 'Power only', 'supply')
      bom.push('USB-C power supply')
      notes.push(
        'Use port 6 as the only data host. Port 9 supplies power alone. No computer data connection or PIO driver in this mode.',
      )
    } else if (!host)
      notes.push('Leave port 9 unplugged. Use a class-compliant MIDI device build on port 6.')
  } else {
    notes.push(
      rp2
        ? 'Keep the LCD HAT off J4. Its keys collide with the card and J2. Leave DVI unused. The board uses GP numbers, not the BCM legend.'
        : 'Check the J5 orientation and revision. Use the actual GP numbers. Validate the non-consecutive SDIO route with a matching PIO driver.',
    )
  }
  if (host) {
    const pio = dev && !linux
    const pins = pio
      ? { dp: c ? 'GP12' : rp2 ? 'GP6' : 'GP28', dm: c ? 'GP13' : rp2 ? 'GP7' : 'GP29' }
      : null
    const connector = pio ? (c ? 'USB-C 9' : 'USB-C J2') : controller
    const power = 'Check CC, cable role and protected VBUS. Prevent reverse current before connecting.'
    add('host', ref('usbHost'), {
      usb: {
        processor: 'main',
        controller: pio ? 'pio' : 'native',
        connector,
        power,
        ...(pio && { pins }),
      },
    })
    if (pio) {
      for (const [s, pin] of Object.entries(pins)) {
        pinSet.add(pin)
        wire(pin, (c ? 'Port 9' : 'J2') + (s === 'dp' ? ' D+' : ' D−') + ' · onboard', 'bus')
      }
      notes.push(
        c
          ? 'PIO host is conditional. The vendor calls for a D+ pull-up change for hot-plug. Check the exact revision and cable first. This build assumes no hardware change has been made.'
          : 'J2 is a proposed PIO host. Verify cable role, CC bias, VBUS and current limit. Use a single power path. Avoid backfeeding the computer.',
      )
      bom.push('Verified host adapter and protected VBUS path')
    }
    const port = linux ? 'OTG host' : pio ? (c ? 'Port 9' : 'J2') : 'Port 6'
    if (has('hub')) {
      wire(port, 'Compatible USB hub', 'bus')
      bom.push('Compatible hub with verified power path')
    }
    const downstream = has('hub') ? 'Hub' : port
    if (has('apc')) {
      wire(downstream, performance ? 'MPK mini mk3 or MIDI keyboard' : 'APC Key 25 mk2', 'bus')
      bom.push(
        performance ? 'MPK mini mk3 or MIDI keyboard · virtual APC via Board Live' : 'APC Key 25 mk2',
      )
    }
    if (has('usb')) {
      wire(downstream, 'USB sound card', 'bus')
      bom.push('USB sound card + monitors')
      notes.push(
        pio
          ? 'USB audio needs isochronous transfers alongside MIDI. This combination has no verified driver or timing budget.'
          : 'Check playback at 48 kHz on a compatible USB sound card. Test audio alone before starting MIDI.',
      )
    }
    if (has('external')) {
      wire(downstream, 'USB MIDI instrument', 'bus')
      bom.push('USB MIDI synth')
    }
    if (!has('apc') && !has('usb')) {
      wire(downstream, 'USB MIDI keyboard', 'bus')
      bom.push('USB MIDI controller')
    }
  }
  if (has('card')) {
    bom.push(linux ? 'Linux microSD' : 'microSD card')
    if (linux || rp2) {
      const type = linux ? 'sdio' : 'spi'
      const pins = linux
        ? { clk: 'BCM48', cmd: 'BCM49', d0: 'BCM50', d1: 'BCM51', d2: 'BCM52', d3: 'BCM53' }
        : { sck: 'GP18', mosi: 'GP19', miso: 'GP20', cs: 'GP21' }
      const part = linux
        ? profile('bench_linuxSD', 'Linux boot microSD', source, [
            { id: 'card', bus: type, role: 'device', signals: Object.keys(pins) },
          ])
        : ref('sd')
      add('storage', part)
      connect('storage', 'card', type, pins, 'native', linux ? 'sdhost' : 'spi0', true)
      for (const [s, pin] of Object.entries(pins))
        wire(pin, 'SD ' + s.toUpperCase() + ' · onboard', 'bus')
    }
  }
  if (!c) {
    const pair = linux ? { sda: 'BCM2', scl: 'BCM3' } : { sda: 'GP4', scl: 'GP5' }
    board.ports.push({
      id: linux ? 'i2c1' : 'i2c0',
      bus: 'i2c',
      role: 'controller',
      native: { sda: [pair.sda], scl: [pair.scl] },
    })
    pinSet.add(pair.sda)
    pinSet.add(pair.scl)
    if (has('oled')) {
      add(
        'oled',
        profile('bench_display', 'OLED · verify 0x3C', source, [
          { id: 'display', bus: 'i2c', role: 'device', address: { fixed: 60 } },
        ]),
      )
      connect('oled', 'display', 'i2c', pair)
      external(pair.sda, 'OLED SDA', 'bus')
      external(pair.scl, 'OLED SCL')
      wire('3V3', 'OLED VCC · ' + header + '1', 'supply')
      wire('GND', 'OLED GND · ' + header + '6', 'ground')
      bom.push(parts.oled)
      notes.push(advice.oled)
    }
    if (!hat) {
      const pins = linux
        ? { bclk: 'BCM18', lrclk: 'BCM19', din: 'BCM21' }
        : { bclk: 'GP12', lrclk: 'GP13', din: 'GP14' }
      const route = {
        id: 'playback',
        bus: 'i2s',
        mode: linux ? 'native' : 'pio',
        resource: linux ? 'pcm' : 'audioTX',
        pins,
      }
      w.routes.push(route)
      Object.values(pins).forEach((p) => pinSet.add(p))
      if (has('line')) {
        add('line', ref('dac'))
        connect('line', 'playback', 'i2s', pins)
        external(pins.bclk, 'DAC BCLK')
        external(pins.lrclk, 'DAC WSEL')
        external(pins.din, 'DAC DIN')
        wire('GND', 'DAC GND · ' + header + '9', 'ground')
        wire('3V3', 'DAC VIN · ' + header + '17', 'supply')
        bom.push(parts.line, 'Line input or active monitors')
        notes.push(
          'Use the 3–5 V VIN variant only after checking regulator headroom. Leave 3Vo and SCLK open. Test both channels at low gain.',
        )
        notes.push(
          linux
            ? 'Enable PCM/I²S with a matching ALSA DAC overlay. Leave the stock LCD HAT off. Its keys use PCM pins.'
            : 'Use GP12/13 clocks and GP14 TX with a 48 kHz I²S driver. Keep the TDM bus role disabled.',
        )
      }
      if (linux) {
        for (const p of ['BCM17', 'BCM22']) {
          terminals.add(p)
          pinSet.add(p)
        }
        if (has('keys') || has('dial')) {
          const dial = has('dial'),
            id = dial ? 'dial' : 'keys',
            ports = dial ? ['phaseA', 'phaseB'] : ['switch1', 'switch2']
          add(id, profile('bench_linux_' + id, parts[id], source, ports.map(gpio)))
          for (const [i, pin] of ['BCM17', 'BCM22'].entries()) {
            connect(id, ports[i], 'gpio', { data: pin })
            external(pin, ports[i], 'input')
          }
          wire('GND', dial ? 'Dial common · P14' : 'Both returns · P14', 'ground')
          notes.push('Use input pull-ups to 3.3 V. Check contacts and debounce in software.')
          bom.push(parts[id])
        }
      }
    }
  }
  if (!linux)
    for (const pin of c ? ['GP12', 'GP13'] : rp2 ? ['GP6', 'GP7'] : ['GP28', 'GP29']) pinSet.add(pin)
  w.pins = [...pinSet]
  if (terminals.size) w.terminals = [...terminals]
  if (hat || kind === 'pi2350') {
    addPanel(d, profiles, board, 'main', linux ? 'linux2' : hat ? 'hat' : 'pi2350')
    if (linux) {
      board.extensions.panel.chip = kind === 'linux' ? 'BCM2835' : 'RP3A0'
      board.extensions.panel.kind = kind
    }
    for (const link of d.connections.filter((l) => l.component.startsWith('main-'))) {
      const meta = ref(d.components.find((c) => c.id === link.component).profile).extensions
      for (const [key, pin] of Object.entries(link.pins)) {
        const signal = key === 'data' ? link.port : key
        if (link.component === 'main-sd') wire(pin, 'SD ' + signal.toUpperCase() + ' · onboard', 'bus')
        else
          wire(
            pin,
            'HAT ' + signal + ' · P' + meta.contacts[signal],
            link.component === 'main-keys' ? 'input' : 'signal',
          )
      }
    }
    if (hat) {
      bom.push('Waveshare 1.3″ LCD HAT')
      notes.push(
        'Fit the HAT unpowered with pin 1 aligned. Power and ground arrive through the header. Check SPI, backlight, three keys and all five joystick actions. Leave I²S off.',
      )
    }
  }
  const scope = performance
    ? 'For the dual USB firmware, choose Akai MPK mini mk3 or Generic USB MIDI and a synth. Use one keyboard and UAC1 stereo PCM16 48 kHz on the hub. APC runs on the board with a virtual panel on the PC. Physical timing needs verification.'
    : linux
      ? 'Linux uses separate hardware and rack files. The browser uses a Pico 2 budget. No Linux image or performance claim.'
      : 'Local musical simulation only. GPIO, USB, display and storage are proposed routes. Check drivers and timing on the actual board.'
  const assembly = {
    version: 1,
    number: b.number,
    trial: b.trial,
    bom,
    wires,
    notes,
    scope,
  }
  d.extensions = { bench: assembly, boardGuide: { review: [...notes] } }
  const design = portableDesign(d, profiles, {})
  const file = await writeDesign(design)
  return { design, file, check: firmwareInput(await readDesign(file)) }
}
