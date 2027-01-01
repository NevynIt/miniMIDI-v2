// XIAO variants from docs/board-survey.md. Keep the references in the
// portable profiles so a downloaded design can be checked independently.
const sense = 'https://files.seeedstudio.com/wiki/XIAO-BLE/Res/260828_XIAO_nRF52840.pdf#page=3'
const rp = 'https://files.seeedstudio.com/wiki/XIAO-RP2350/res/Seeed-Studio-XIAO-RP2350-v1.0.pdf#page=5'
const round =
  'https://files.seeedstudio.com/wiki/round_display_for_xiao/SeeedStudio_Round_Display_for_XIAO_v1.1_SCH_230407.pdf'
const panel = 'https://files.seeedstudio.com/wiki/round_display_for_xiao/GJX0128A4-15HY_Datasheet.pdf'
const touch =
  'https://github.com/Seeed-Studio/Seeed_Arduino_RoundDisplay/blob/main/src/lv_xiao_round_screen.h'
const expansion =
  'https://files.seeedstudio.com/wiki/Seeeduino-XIAO-Expansion-Board/document/Seeeduino%20XIAO%20Expansion%20board_v1.0_SCH_200824.pdf'
const oled = 'https://wiki.seeedstudio.com/Seeeduino-XIAO-Expansion-Board/'
const esp = 'https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/'

function controller(id, sda, scl) {
  return { id, bus: 'i2c', role: 'controller', native: { sda: [sda], scl: [scl] } }
}

function configure(board, kind) {
  if (board.wiring) return
  const routes = [],
    reserved = [],
    internal = []
  let chip, pins, sources
  const extra = {}
  if (kind === 'esp') {
    chip = 'ESP32-S3R8'
    sources = [esp]
    // Base module edge contacts only. D6 and D7 are UART TX and RX.
    pins = [1, 2, 3, 4, 5, 6, 43, 44, 7, 8, 9].map((n) => 'GPIO' + n)
    board.ports.push(controller('i2c0', pins[4], pins[5]))
    routes.push({
      id: 'header',
      bus: 'spi',
      mode: 'native',
      resource: 'spi2',
      pins: { sck: pins[8], miso: pins[9], mosi: pins[10] },
    })
  } else if (kind === 'sense') {
    chip = 'nRF52840'
    sources = [sense, 'https://wiki.seeedstudio.com/XIAO_BLE/']
    // Model IDs cannot contain dots. P0_07 denotes Nordic P0.07.
    pins = [
      'P0_02',
      'P0_03',
      'P0_28',
      'P0_29',
      'P0_04',
      'P0_05',
      'P1_11',
      'P1_12',
      'P1_13',
      'P1_14',
      'P1_15',
    ]
    internal.push('P0_07', 'P0_27', 'P1_08', 'P0_11', 'P1_10', 'P1_00', 'P0_16')
    board.ports.push(controller('header', pins[4], pins[5]), controller('internal', 'P0_07', 'P0_27'))
  } else {
    chip = 'RP2350A'
    sources = [
      rp,
      'https://wiki.seeedstudio.com/xiao_rp2350_arduino/',
      ...(kind === 'xiao' ? [] : [kind === 'display' ? round : expansion]),
    ]
    // D11–D18 are underside pads, outside the two XIAO header rows.
    pins = [26, 27, 28, 5, 6, 7, 0, 1, 2, 4, 3, 21, 20, 17, 16, 11, 12, 10, 9].map((n) => 'GP' + n)
    board.ports.push(controller('i2c1', pins[4], pins[5]), controller('i2c0', pins[14], pins[13]))
    const tx = { sck: pins[8], mosi: pins[10] }
    routes.push({
      id: 'card',
      bus: 'spi',
      mode: 'native',
      resource: 'spi0',
      pins: { ...tx, miso: pins[9] },
    })
    if (kind === 'display') {
      // J9 has no MISO. Both devices use SPI0 with independent GPIO selects.
      routes.push({ id: 'lcd', bus: 'spi', mode: 'native', resource: 'spi0', pins: tx })
      reserved.push(pins[0])
      extra.batterySense = { adc: pins[0], switch: 'SW2.1', connected: true }
      extra.backlight = { pin: pins[6], switch: 'SW2.2', connected: true }
    }
  }
  const pinout = Object.fromEntries(pins.map((pin, i) => ['D' + i, pin]))
  board.extensions ??= {}
  board.extensions.xiao = { kind, chip, pinout, sources, ...extra }
  const all = [...pins, ...internal]
  board.wiring = { pins: all, terminals: all.filter((p) => !reserved.includes(p)), reserved, routes }
}

// Each entry describes a device port and the controller pins for this instance.
const gpio = (id, data) => ({ id, bus: 'gpio', signals: ['data'], pins: { data } })
const spi = (id, pins) => ({ id, bus: 'spi', signals: Object.keys(pins), pins })
const i2c = (id, address, sda, scl) => ({ id, bus: 'i2c', address, pins: { sda, scl } })

export function addSensors(d, profiles, board, id, kind) {
  if (!['sense', 'display', 'oled', 'esp', 'xiao'].includes(kind)) return
  configure(board, kind)
  if (kind === 'esp' || kind === 'xiao') return // No peripheral fitted to the base header.

  const i2cBus = id + (kind === 'sense' ? '_internal_i2c' : '_i2c')
  function device(key, name, sources, links, extensions = {}) {
    const profile = 'xiao_' + key
    const component = id + '_' + key
    if (d.components.some((c) => c.id === component)) return
    let part = profiles.find((p) => p.id === profile)
    if (!part) {
      const ports = links.map(({ pins, ...port }) => ({ ...port, role: 'device' }))
      part = {
        kind: 'hardware-profile',
        version: 1,
        id: profile,
        revision: 1,
        type: 'peripheral',
        name,
        source: sources.join(' • '),
        ports,
        extensions,
      }
      profiles.push(part)
    }
    d.components.push({ id: component, profile, revision: part.revision })
    for (const { id: port, bus: type, pins, address } of links) {
      const connection = component + '_' + port
      // Each GPIO is a separate net. I²C and SPI are shared per controller.
      const bus = { gpio: connection + '_gpio', i2c: i2cBus, spi: id + '_spi' }[type]
      if (!d.buses.some((b) => b.id === bus)) d.buses.push({ id: bus, type, controller: id })
      const link = { id: connection, component, port, bus, pins }
      if (address?.choices) link.address = address.choices[0]
      d.connections.push(link)
      for (const signal of Object.keys(pins)) d.locks.push({ connection, signal })
    }
  }

  if (kind === 'sense') {
    device(
      'imu',
      'LSM6DS3TR-C accelerometer and gyroscope',
      [sense, 'https://www.st.com/resource/en/datasheet/lsm6ds3tr-c.pdf'],
      [i2c('imu', { fixed: 0x6a }, 'P0_07', 'P0_27'), gpio('power', 'P1_08'), gpio('int1', 'P0_11')],
      { power: 'Active high, also supplies the internal I²C pull-ups', int1: 'Input to MCU' },
    )
    // The model checks physical GPIO occupancy. Firmware must configure PDM.
    device(
      'mic',
      'MSM261D3526H1CPM PDM microphone',
      [sense],
      [gpio('power', 'P1_10'), gpio('clk', 'P1_00'), gpio('data', 'P0_16')],
      { pdm: { clk: 'MCU output', data: 'MCU input', power: 'Active high', lr: 'GND' } },
    )
    return
  }

  const p = board.extensions.xiao.pinout
  const control = (port, address) => i2c(port, address, p.D4, p.D5)
  const tx = { sck: p.D8, mosi: p.D10 }
  if (kind === 'display') {
    device(
      'lcd',
      'GC9A01 round LCD 240×240',
      [round, panel],
      [spi('display', { ...tx, cs: p.D1 }), gpio('dc', p.D3), gpio('backlight', p.D6)],
      { reset: 'Shared RC reset with touch controller', backlight: 'SW2.2 closed' },
    )
    device(
      'touch',
      'CHSC6413 capacitive touch',
      [round, panel, touch],
      [control('touch', { fixed: 0x2e }), gpio('interrupt', p.D7)],
      { interrupt: 'Active low input to MCU' },
    )
  } else {
    device(
      'oled',
      'SSD1306 OLED 128×64',
      [expansion, oled],
      [control('display', { choices: [0x3c, 0x3d], method: 'JP1 solder bridge, default low' })],
    )
    device('button', 'User button K1', [expansion], [gpio('button', p.D1)], {
      button: 'Active low input, enable pull-up',
    })
    device('buzzer', 'Passive buzzer', [expansion, oled], [gpio('drive', p.D3)], {
      drive: 'MCU output through the stock buzzer link',
    })
  }
  device(
    'rtc',
    'PCF8563 real-time clock',
    [round, expansion, 'https://www.nxp.com/docs/en/data-sheet/PCF8563.pdf'],
    [control('clock', { fixed: 0x51 })],
  )
  device('sd', 'microSD socket', [round, expansion], [spi('card', { ...tx, miso: p.D9, cs: p.D2 })], {
    media: 'unknown',
  })
}
