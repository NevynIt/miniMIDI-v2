// Fixed musical endpoints. The P4's MIPI, wireless coprocessor and Ethernet
// interfaces are outside the current hardware-design bus vocabulary.
const tab5 = 'https://docs.m5stack.com/en/core/Tab5'
const nano = 'https://files.waveshare.com/wiki/ESP32-P4-NANO/ESP32-P4-NANO-schematic.pdf'
const pin = (n) => 'GPIO' + n
export function addP4(d, profiles, board, id, kind) {
  const tab = kind === 'tab',
    source = tab ? tab5 : nano
  const pair = tab ? { sda: pin(31), scl: pin(32) } : { sda: pin(7), scl: pin(8) }
  const audio = tab
    ? { bclk: pin(27), lrclk: pin(29), din: pin(26) }
    : { bclk: pin(12), lrclk: pin(10), din: pin(9) }
  const card = { clk: pin(43), cmd: pin(44), d0: pin(39), d1: pin(40), d2: pin(41), d3: pin(42) }
  if (!board.wiring) {
    board.source = source
    board.ports.push({
      id: 'i2c0',
      bus: 'i2c',
      role: 'controller',
      native: { sda: [pair.sda], scl: [pair.scl] },
    })
    const terminals = (tab ? [30, 28, 23, 22] : [13, 11, 53]).map(pin)
    board.wiring = {
      pins: [...Object.values(pair), ...Object.values(audio), ...Object.values(card), ...terminals],
      reserved: [],
      terminals,
      routes: [
        { id: 'audio', bus: 'i2s', mode: 'native', resource: 'i2s0', pins: audio },
        { id: 'media', bus: 'sdio', mode: 'native', resource: 'sdmmc', pins: card },
      ],
    }
  }
  function part(key, name, ports, ref = source) {
    const profile = 'guide_' + kind + '_' + key,
      component = id + '_' + key
    const endpoints = []
    for (const [port, value] of Object.entries(ports)) {
      const bus =
        typeof value === 'number'
          ? 'i2c'
          : typeof value === 'string'
            ? 'gpio'
            : port === 'card'
              ? 'sdio'
              : 'i2s'
      const pins = bus === 'gpio' ? { data: value } : bus === 'i2c' ? pair : value
      const connection = component + '_' + port,
        wire = bus === 'gpio' ? connection : id + '_' + bus
      endpoints.push({
        id: port,
        bus,
        role: bus === 'i2s' ? 'sink' : 'device',
        ...(bus === 'i2c' ? { address: { fixed: value } } : { signals: Object.keys(pins) }),
      })
      if (!d.buses.some((b) => b.id === wire)) d.buses.push({ id: wire, type: bus, controller: id })
      d.connections.push({ id: connection, bus: wire, component, port, pins: { ...pins } })
      for (const signal of Object.keys(pins)) d.locks.push({ connection, signal })
    }
    if (!profiles.some((p) => p.id === profile))
      profiles.push({
        kind: 'hardware-profile',
        version: 1,
        id: profile,
        name,
        type: 'peripheral',
        source: ref,
        revision: 1,
        ports: endpoints,
      })
    d.components.push({ id: component, profile, revision: 1 })
  }
  part('card', 'microSD slot', { card })
  if (tab) {
    part('imu', 'BMI270 accelerometer and gyroscope', { motion: 0x68 })
    part('audio', 'ES8388 playback', { control: 0x10, playback: audio, mclk: pin(30) })
    part('mic', 'ES7210 capture · shared audio clocks', { control: 0x40, adcData: pin(28) })
    part('lcd', 'MIPI panel · GT911 variant', { touch: 0x14, interrupt: pin(23), backlight: pin(22) })
  } else {
    part(
      'codec',
      'ES8311 audio',
      { control: 0x18, playback: audio, mclk: pin(13), adcData: pin(11), ampEnable: pin(53) },
      source + ' • https://files.waveshare.com/wiki/common/ES8311.user.Guide.pdf#page=10',
    )
  }
}
