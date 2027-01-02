import { Connection } from './stage-standard.mjs'

class Inspector extends Connection {
  async identify() {
    const reply = await this.ask('id', 3000)
    const board = /^MMHW1 rp2040-pizero (ram|rack)$/.exec(reply)
    if (board) return { mode: board[1] }
    if (/^MMHW2 rp2040-pizero (idle|rack)$/.test(reply)) return { mode: 'resident' }
    const loader = await super.identify(reply)
    if (loader.target !== 'rp2040')
      throw Error('This receiver is not an RP2040. Check the selected board.')
    return loader
  }
}

// Only complete, length-checked snapshots. USB product strings are display text.
export function snapshot(line) {
  const fields = line.split('|')
  const header = /^CHECK1 ([012])([01])([a-f0-9]{4})([a-f0-9]{4})$/.exec(fields.shift())
  const invalid = () => Error('Incomplete hardware report. Run the check again.')
  if (!header || fields.pop() !== 'END' || fields.length > 7) throw invalid()
  const ports = fields.map((field) => {
    const match = /^MIDI ([a-f0-9]{29}) ([ -~]{0,47})$/.exec(field)
    if (!match) throw invalid()
    const value = (i, j) => parseInt(match[1].slice(i, j), 16)
    return {
      id: match[1].slice(0, 3),
      socket: value(3, 5),
      usb: match[1].slice(5, 9) + ':' + match[1].slice(9, 13),
      inputs: value(13, 15),
      outputs: value(15, 17),
      notes: value(17, 25),
      note: value(25, 27),
      channel: value(27, 29),
      name: match[2].trim(),
    }
  })
  return { sd: Number(header[1]), hub: header[2] === '1' ? header[3] + ':' + header[4] : '', ports }
}

export function hardwareCheck() {
  const $ = (id) => document.getElementById(id)
  const start = $('checkHardware'),
    stop = $('stopCheck'),
    boot = $('checkBoot')
  const status = $('checkStatus'),
    results = $('checkResults'),
    loader = $('checkLoader')
  let pending = false,
    stopped = false,
    receiver
  const set = (message) => {
    status.textContent = message
  }
  const pause = () => {
    stopped = true
  }
  stop.onclick = pause
  function row(title, message, passed) {
    const item = document.createElement('li')
    const name = document.createElement('strong')
    name.textContent = title
    item.dataset.ok = String(passed)
    item.append(name, document.createTextNode(message))
    results.append(item)
  }
  function show(report, baseline) {
    results.replaceChildren()
    row(
      'microSD',
      [
        'No response to initialization',
        'Card responded, sector 0 read or CRC failed',
        'Sector 0 read successfully · CRC verified',
      ][report.sd],
      report.sd === 2,
    )
    row(
      'USB hub',
      report.hub ? 'Detected on J2 · ' + report.hub : 'No external hub detected on J2',
      !!report.hub,
    )
    if (!report.ports.length) row('USB MIDI', 'No MIDI interface detected yet', false)
    for (const p of report.ports) {
      // A newly attached device starts its own note count at zero.
      const notes = p.notes !== (baseline.get(p.id) ?? 0)
      const route = p.socket ? 'Hub port ' + p.socket : 'Direct on J2'
      const name = p.name || 'USB MIDI'
      row(
        name,
        [
          route,
          p.usb,
          p.inputs ? 'MIDI input detected' : 'Output only',
          !p.inputs
            ? ''
            : notes
              ? 'Note ' + p.note + ' on channel ' + p.channel
              : 'No new note yet',
        ]
          .filter(Boolean)
          .join(' · '),
        !!p.inputs,
      )
    }
  }
  async function inspect() {
    if (pending) return
    if (!navigator.serial) return set('Open this page in a desktop browser with Web Serial.')
    pending = true
    stopped = false
    receiver = null
    start.disabled = true
    loader.hidden = true
    results.replaceChildren()
    set('Choose the serial port for the RP2040-PiZero on J1.')
    let link,
      opened = false
    try {
      const port = await navigator.serial.requestPort()
      if (stopped) return
      link = new Inspector(port)
      const board = await link.open()
      opened = true
      if (stopped) return
      if (!board.mode) {
        set(
          'MM2 receiver detected · RP2040 ' +
            board.uid +
            '. It cannot inspect J2 or the SD card on its own.',
        )
        receiver = { port, uid: board.uid }
        loader.hidden = false
        boot.disabled = board.live
        if (board.live) set('Stop the running MM2 group before restarting in BOOTSEL.')
        return
      }
      stop.hidden = false
      const mode =
        board.mode === 'ram'
          ? 'RAM check'
          : board.mode === 'resident'
            ? 'Resident loader'
            : 'Performance firmware'
      set(mode + ' · Reading microSD and USB devices…')
      const first = snapshot(await link.ask('scan', 4000))
      const baseline = new Map(first.ports.map((p) => [p.id, p.notes]))
      show(first, baseline)
      set(mode + ' · Press a key now. Listening for 15 seconds…')
      const until = performance.now() + 15000
      while (!stopped && performance.now() < until) {
        await new Promise((resolve) => setTimeout(resolve, 350))
        if (!stopped) show(snapshot(await link.ask('check', 2000)), baseline)
      }
      set(mode + ' · Last reading shown. Run the check again to refresh.')
    } catch (e) {
      results.replaceChildren()
      set(
        e.name === 'NotFoundError'
          ? 'No port selected.'
          : 'Could not read the PiZero. Disconnect Board Live or Firmware Designer and choose J1. ' +
              e.message,
      )
    } finally {
      if (opened) await link.close().catch(() => {})
      stop.hidden = true
      pending = start.disabled = false
    }
  }
  start.onclick = inspect
  boot.onclick = async () => {
    if (
      pending ||
      !receiver ||
      !confirm(
        'Restart RP2040 ' + receiver.uid + ' in BOOTSEL? Confirm this is your RP2040-PiZero.',
      )
    )
      return
    pending = start.disabled = boot.disabled = true
    const link = new Inspector(receiver.port)
    let opened = false
    try {
      const board = await link.open()
      opened = true
      if (board.uid !== receiver.uid || board.live)
        throw Error('Select the same idle MM2 receiver again.')
      await link.ok('bootsel')
      set(
        'Copy the RAM check UF2 to RPI-RP2. When the drive disappears, choose Check connected hardware again.',
      )
    } catch (e) {
      set('Could not restart MM2. ' + e.message)
    } finally {
      if (opened) await link.close().catch(() => {})
      pending = start.disabled = false
    }
  }
  return (visible) => {
    if (!visible) {
      pause()
      receiver = null
      loader.hidden = true
      results.replaceChildren()
      set('')
    }
    $('piCheck').hidden = !visible
  }
}
