import catalogue from './catalogue.mjs'
export const groups = {
  'USB & routing': {
    bridge: 'MIDI bridge',
    host: 'USB host',
    pc: 'Computer connection',
    duo: 'Computer to computer',
    hub: 'Built-in USB hub',
    expand: 'External hub',
    usb: 'USB audio out to DAC',
    stream: 'USB audio to computer',
  },
  'Play & record': {
    synth: 'Synth',
    audio: 'Built-in audio out',
    dac: 'I²S DAC module',
    sd: 'microSD slot',
    screen: 'Display',
    stick: 'Joystick',
    seq: 'Sequencer',
    monitor: 'USB MIDI monitor',
  },
  'Gestures & expansion': {
    strip: 'Expressive strip',
    pads: 'Capacitive pads',
    flex: 'Custom electrodes',
    touch: 'Touchscreen',
    motion: 'Tilt / accelerometer',
    mic: 'Microphone',
    ble: 'Bluetooth LE',
    wifi: 'Wi-Fi',
    lan: 'Ethernet',
    bank: 'Module bank',
    tdm: 'Wired TDM pair',
  },
}
export const labels = Object.assign({}, ...Object.values(groups))
export const items = new Map(catalogue.map((x) => [x.code, x]))
export const modules = [
  'xiao',
  'zero',
  'zeroM',
  'z2350',
  'z2350M',
  'esp',
  'sense',
  'x2040',
  'xplus',
  'plus2040',
  'plus2350',
  'picoH',
  'picoW',
  'pico2W',
  'pico',
  'pico2',
]
export const references = {
  wired: 'wired-r9',
  picoAudio: 'pico2-audio-usb',
  picoUsb: 'usb',
  playback: 'pico-playback',
}
export const reviewed = {
  zero: 'Bench · Delta and probe',
  alpha: 'Bench · Alpha',
  charlie: 'Bench · Charlie',
  wired: 'Bench · R9 wiring',
  usbC: 'WS34641 · dual USB firmware',
  pi2040: 'Header conflict audit',
}
export const kit = (code) => ({ code, qty: 1 })
export function pairType(rows) {
  const codes = rows.flatMap(({ code, qty }) => Array(qty).fill(code))
  if (codes.length !== 2) return ''
  if (codes.includes('alpha') && codes.includes('charlie')) return 'r9'
  if (codes.every((code) => ['pico', 'pico2'].includes(code))) return 'breadboard'
  return ''
}
export function coverage(rows) {
  const features = new Set()
  let devices = 0,
    cpus = 0,
    total = 0,
    unpriced = 0
  for (const { code, qty } of rows) {
    const item = items.get(code)
    for (const f of item.features) features.add(f)
    const count = qty * (['duo', 'wired'].includes(code) ? 2 : code === 'flex' ? 0 : 1)
    cpus += count
    if (item.features.includes('pc')) devices += count
    if (item.price === null) unpriced += qty
    else total += Math.round(item.price * 100) * qty
    if (modules.includes(code) || code === 'duo') features.add('bank')
  }
  if (pairType(rows)) features.add('tdm')
  if (cpus) features.add('seq')
  if (features.has('host')) {
    features.add('expand')
    features.add('usb')
    features.add('bridge')
  }
  if (devices) {
    features.add('stream')
    features.add('monitor')
  }
  if (devices >= 2) {
    features.add('duo')
    features.add('bridge')
  }
  // Count only configurations with a sound path (including an external USB endpoint).
  if (['usb', 'stream', 'dac', 'audio'].some((f) => features.has(f))) features.add('synth')
  return { features, cpus, total, unpriced, devices }
}
export const missing = (rows, wants) => {
  const available = coverage(rows).features
  return wants.filter((key) => !available.has(key))
}
// The performance runtime owns both ports. Keep the candidate PIO-host
// topology for other designs, including banks and MIDI-only bridges.
export function boardLiveTarget(rows, wants) {
  if(rows.length===1 && rows[0].qty===1 && ['pico','zero','zeroM'].includes(rows[0].code))
    return wants.includes('synth') && wants.includes('pc') && !missing(rows,wants).length
  return (
    rows.length === 1 &&
    ['usbC', 'pi2040'].includes(rows[0].code) &&
    rows[0].qty === 1 &&
    wants.includes('synth') &&
    (wants.includes('usb') || wants.includes('host')) &&
    !missing(rows, wants).length
  )
}
export function notes(rows, wants) {
  const { features: f, cpus } = coverage(rows)
  const notes = []
  for (const { code } of rows) {
    const caveat = {
      hat: 'Check J2 cable, power and role signalling. The SDIO pins require a suitable PIO driver.',
      pi2350: 'Check J2 cable, power and role signalling. The SDIO pins require a suitable PIO driver.',
      usbC: boardLiveTarget(rows, wants)
        ? 'USB-C 9 hosts one MIDI keyboard and a UAC1 stereo 48 kHz sound card via hub. USB-C 6 connects to Board Live on the computer.'
        : 'This map uses the candidate PIO host. The standalone APC example uses the native host instead.',
      teensy:
        'The SD socket and device are mapped. The independent second native USB controller needs a separate host driver and route.',
      tab: 'GPIO covers GT911 control, backlight, BMI270, audio and SD. Verify MIPI, wireless and the second USB controller separately.',
      nano: 'GPIO covers codec, amplifier and storage. Validate USB and Ethernet separately.',
      fruit: 'Check DAC control, MCLK, 5 V enable and hub drivers separately.',
      linux: 'Header I²C only. Confirm the OS, storage and OTG setup.',
      linux2: 'The HAT map uses BCM pin numbers. Confirm the OS, storage and OTG setup.',
      alpha: 'The R9 profile covers TDM and display wiring. Plan native USB separately.',
      charlie:
        'The R9 peer has two TDM ports. Pair with WeAct to connect them. Plan native USB separately.',
    }[code]
    if (caveat) notes.push(caveat)
  }
  if (wants.includes('bridge') && f.has('host') && !f.has('hub'))
    notes.push('For two downstream instruments, add a powered hub and test MIDI routing.')
  if (wants.includes('usb'))
    notes.push(
      'USB audio out requires a compatible USB DAC, host driver and isochronous bandwidth. Add a hub to share a single host socket with a controller.',
    )
  if (wants.includes('stream'))
    notes.push('A computer audio stream needs USB Audio device firmware and a bandwidth check.')
  if (wants.includes('synth') && !wants.includes('usb') && !f.has('dac') && !f.has('audio'))
    notes.push('Choose an external audio destination and budget the synth and USB workload together.')
  if (wants.includes('duo') || f.has('duo'))
    notes.push(
      'Use one independent device per computer. Verify the internal link and separate upstream power paths before connection.',
    )
  if (cpus > 1)
    notes.push(
      'Multi-processor plan. Firmware allocation, transport and synchronisation need review. The local rack runs on a single target.',
    )
  if (wants.includes('bank'))
    notes.push(
      'Choose the number of modules and a mounting method. Price excludes sockets, wiring and board.',
    )
  return notes
}
