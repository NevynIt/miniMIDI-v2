const piZero = 'https://files.waveshare.com/wiki/RP2350-PiZero/RP2350-PiZero.pdf'
const hat = 'https://files.waveshare.com/upload/a/a6/1.3inch-LCD-HAT-Schematic.pdf'
const round = 'https://files.waveshare.com/wiki/RP2350-Touch-LCD-1.28/RP2350-Touch-LCD-1.28'
const imu =
  'https://www.qstcorp.com/upload/pdf/202210/13-52-27%20QMI8658C%20Datasheet%20Rev%20A%20%281%29.pdf#page=12'
const gpioFunctions = 'https://datasheets.raspberrypi.com/rp2350/rp2350-datasheet.pdf#page=18'

// HAT P2 mates with J5 by physical contact. BCM labels differ from RP GPIOs.
const panels = {
  hat: {
    chip: 'RP2350B',
    sources: [piZero, hat, 'https://www.waveshare.com/wiki/1.3inch_LCD_HAT', gpioFunctions],
    devices: {
      lcd: {
        profile: 'waveshareHatLcd',
        name: '1.3-inch LCD HAT · ST7789',
        source: hat,
        spi: { sck: 'GP10', mosi: 'GP11', cs: 'GP8' },
        outputs: { dc: 'GP25', reset: 'GP27', backlight: 'GP24' },
        resolution: [240, 240],
        chipSelect: 'GPIO, active low',
        contacts: { mosi: 19, sck: 23, cs: 24, dc: 22, reset: 13, backlight: 18 },
      },
      keys: {
        profile: 'waveshareHatKeys',
        name: 'LCD HAT · keys and five-way joystick',
        source: hat,
        inputs: {
          key1: 'GP21',
          key2: 'GP20',
          key3: 'GP16',
          up: 'GP6',
          down: 'GP19',
          left: 'GP15',
          right: 'GP26',
          press: 'GP13',
        },
        activeLow: true,
        pull: 'up',
        contacts: { key1: 40, key2: 38, key3: 36, up: 31, down: 35, left: 29, right: 37, press: 33 },
      },
      sd: {
        profile: 'wavesharePiZeroSD',
        name: 'RP2350-PiZero · J1 microSD',
        source: piZero,
        sdio: { clk: 'GP30', cmd: 'GP31', d0: 'GP40', d1: 'GP41', d2: 'GP42', d3: 'GP43' },
        note: 'Socket only. Verify a PIO driver for the gap between CMD and D0 and confirm media.',
      },
    },
  },
  round: {
    chip: 'RP2350A',
    sources: [
      round + '.pdf',
      'https://www.waveshare.com/wiki/RP2350-Touch-LCD-1.28',
      round + '.zip',
      imu,
      gpioFunctions,
    ],
    devices: {
      lcd: {
        profile: 'waveshareRoundLcd',
        name: 'Onboard round LCD · GC9A01A',
        source: round + '.pdf',
        spi: { sck: 'GP10', mosi: 'GP11', miso: 'GP12', cs: 'GP9' },
        outputs: { dc: 'GP8', reset: 'GP13', backlight: 'GP25' },
        resolution: [240, 240],
        shape: 'round',
      },
      touch: {
        profile: 'waveshareRoundTouch',
        name: 'Capacitive touchscreen · CST816S',
        source: round + '.zip',
        address: 0x15,
        inputs: { interrupt: 'GP21' },
        outputs: { reset: 'GP22' },
      },
      imu: {
        profile: 'waveshareRoundImu',
        name: 'Six-axis IMU · QMI8658C',
        source: round + '.pdf',
        address: 0x6b,
        inputs: { int1: 'GP23', int2: 'GP24' },
        addressStrap: 'U3 pin 1 (SA0) grounded',
        datasheet: imu,
      },
    },
  },
}

panels.pi2350 = { chip: 'RP2350B', sources: [piZero], devices: { sd: panels.hat.devices.sd } }
// Same HAT connector. Linux uses BCM numbering, not J5 RP2350 GPIOs.
panels.linux2 = {
  chip: 'RP3A0',
  sources: [hat, 'https://www.waveshare.com/wiki/1.3inch_LCD_HAT'],
  devices: {
    lcd: {
      ...panels.hat.devices.lcd,
      profile: 'linuxHatLcd',
      spi: { mosi: 'BCM10', sck: 'BCM11', cs: 'BCM8' },
      outputs: { dc: 'BCM25', reset: 'BCM27', backlight: 'BCM24' },
    },
    keys: {
      ...panels.hat.devices.keys,
      profile: 'linuxHatKeys',
      inputs: {
        key1: 'BCM21',
        key2: 'BCM20',
        key3: 'BCM16',
        up: 'BCM6',
        down: 'BCM19',
        left: 'BCM5',
        right: 'BCM26',
        press: 'BCM13',
      },
    },
  },
}

// Profiles describe the fixed layout once. Each instance owns its buses and locks.
export function addPanel(d, profiles, board, id, kind) {
  if (!Object.hasOwn(panels, kind)) throw Error('Unknown panel ' + kind)
  const panel = panels[kind]
  board.extensions ??= {}
  board.extensions.panel = { kind, chip: panel.chip, sources: [...panel.sources] }
  const wiring = (board.wiring ??= {})
  wiring.reserved ??= []
  wiring.routes ??= []
  const pins = new Set(wiring.pins)
  const terminals = new Set(wiring.terminals)

  for (const [part, spec] of Object.entries(panel.devices)) {
    const { profile, name, source, spi, sdio, address, ...metadata } = spec
    const component = id + '-' + part
    const existing = d.components.find((c) => c.id === component)
    if (existing?.profile === profile) continue
    if (existing) throw Error('Component ID already in use: ' + component)
    const ports = []
    function connect(port, type, mapping, bus = component + '-' + port + '-bus') {
      const connection = component + '-' + port
      const signals = Object.keys(mapping)
      const fields = type === 'i2c' ? { address: { fixed: address } } : { signals }
      ports.push({ id: port, bus: type, role: 'device', ...fields })
      if (!d.buses.some((b) => b.id === bus)) d.buses.push({ id: bus, type, controller: id })
      d.connections.push({ id: connection, bus, component, port, pins: { ...mapping } })
      for (const signal of signals) {
        pins.add(mapping[signal])
        d.locks.push({ connection, signal })
      }
    }

    if (spi || sdio) {
      const bus = spi ? 'spi' : 'sdio'
      const resource = spi ? (kind === 'linux2' ? 'spi0' : 'spi1') : 'pioSDIO'
      const route = 'panel-' + bus
      if (!wiring.routes.some((r) => r.id === route)) {
        // J1 needs an explicit route, outside the consecutive-pin PIO template.
        const routePins = { ...(spi ?? sdio) }
        // GP8 is software CS. Lock it on the link, outside the SPI1 mux.
        if (spi && kind === 'hat') delete routePins.cs
        wiring.routes.push({ id: route, bus, mode: spi ? 'native' : 'pio', resource, pins: routePins })
      }
      connect(spi ? 'display' : 'card', bus, spi ?? sdio)
    }
    if (address !== undefined) {
      const pair = { sda: 'GP6', scl: 'GP7' }
      if (!board.ports.some((p) => p.id === 'i2c1'))
        board.ports.push({
          id: 'i2c1',
          bus: 'i2c',
          role: 'controller',
          native: { sda: [pair.sda], scl: [pair.scl] },
        })
      connect('sensor', 'i2c', pair, id + '-i2c1')
    }
    // GPIO ports carry just "data". Keep direction and switch semantics in the profile.
    for (const [signal, pin] of Object.entries({ ...spec.inputs, ...spec.outputs })) {
      terminals.add(pin)
      connect(signal, 'gpio', { data: pin })
    }
    if (!profiles.some((p) => p.id === profile))
      profiles.push({
        kind: 'hardware-profile',
        version: 1,
        id: profile,
        revision: 1,
        name,
        type: 'peripheral',
        source,
        ports,
        extensions: structuredClone(metadata),
      })
    d.components.push({ id: component, profile, revision: 1 })
  }
  wiring.pins = [...pins]
  if (terminals.size) wiring.terminals = [...terminals]
}
