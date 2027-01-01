// Only the board runs musical code. Instrument tabs exchange MIDI via Virtual Rig.
import { mountPanel, playPCM } from './stage-standard.mjs'
import { prepareStage } from './stage-engine.mjs'
import { merge, satellites } from './stage-links.mjs'
import { standard } from './transfer.mjs'
const $ = (id) => document.getElementById(id)
$('designer').href = new URL('planner.html?plan=build', standard)
let link,
  ports,
  panel,
  mask,
  context,
  gain,
  next = 0,
  muted = true,
  peak = 0,
  gaps = 0,
  expected,
  stamp = 0
let lamps = new Uint8Array(128),
  names = [],
  pending = new Uint8Array(),
  pcm = new Int16Array(512),
  index = 0
function report(text) {
  $('error').textContent = text
}
function write(bus, [s, n = 0, v = 0]) {
  const l = link
  if (!l?.writer || n > 127 || v > 127) return
  if (l.writer.desiredSize < -256) {
    report('Serial queue full. Disconnecting.')
    disconnect(l)
    return
  }
  l.writer.write(Uint8Array.of(245, bus, s, n, v)).catch(() => disconnect(l))
}
const localOwner = {}
const apcEvents = merge(write)
const heartbeat = () => write(13, [254])
function input(bus) {
  return merge((_, msg) => write(bus, msg))
}
function route(bits) {
  ports?.dispose()
  mask = bits
  const inputs = new Map()
  if (bits & 2) inputs.set('circuitTracks', input(3))
  if (bits & 4) inputs.set('midiKeys', input(4))
  if (bits & 8) inputs.set('mpkMini3', input(2))
  const apc = bits & 1 ? apcEvents : null
  ports = satellites(inputs, apc, false, () => {}, report, false)
  $('controller').hidden = !apc
  $('guide').open = false
  $('state').textContent = 'Connected · MMR1'
  $('sound').disabled = $('panic').disabled = false
}
const profiles = [
  'APC keys',
  'APC panel',
  'MPK mini mk3',
  'Circuit Tracks',
  'Generic USB MIDI',
  'MicroFreak',
  'Pads',
  'Direct only',
]
const devices = new Map()
const hex = (n) => n.toString(16).padStart(4, '0')
function usbReport(d) {
  const [, id, socket, itf, vl, vh, pl, ph, rx, tx, cable, role, roles, wire, version] = d
  if (id > 6 || rx > 16 || tx > 16 || cable > 15 || role > 7 || wire > 15 || version > 127) return
  let dev = devices.get(id)
  if (dev && (dev.version !== version || !(rx || tx))) {
    dev.box.remove()
    devices.delete(id)
    dev = null
  }
  $('devices').hidden = !(devices.size || rx || tx)
  if (!(rx || tx)) return
  if (!dev) {
    const box = document.createElement('article')
    const name = document.createElement('strong')
    name.textContent =
      (socket ? 'Hub port ' + socket : 'Direct USB') +
      ' · ' +
      hex(vl + 256 * vh) +
      ':' +
      hex(pl + 256 * ph) +
      ' · interface ' +
      itf +
      ($('bridge').hidden ? '' : ' · PC MIDI port ' + (id + 2))
    box.append(name, document.createElement('br'))
    function picker(title, options, send) {
      const field = document.createElement('label')
      const select = document.createElement('select')
      for (const [i, label] of options) select.add(new Option(label, i))
      select.onchange = () => send(+select.value)
      field.append(title, select)
      box.append(field)
      return select
    }
    const choices = profiles.map((s, i) => [i, s]).filter(([i]) => i === 7 || roles & (1 << i))
    if ($('bridge').hidden) choices[choices.length - 1][1] = 'Mute'
    const channels = Array.from({ length: rx }, (_, i) =>
      picker('Cable ' + (i + 1) + ' → rack', choices, (v) =>
        write(12, [128 | version, id * 16 + i, v]),
      ),
    )
    const total = Math.max(rx, tx)
    const thru =
      total > 1 && !$('bridge').hidden
        ? picker(
            'Direct PC cable',
            Array.from({ length: total }, (_, i) => [i, i + 1]),
            (v) => write(11, [128 | version, id * 16 + v, 0]),
          )
        : null
    if (!rx) box.append('MIDI output only')
    $('usbRoutes').append(box)
    dev = { box, version, channels, thru }
    devices.set(id, dev)
  }
  if (dev.channels[cable] && document.activeElement !== dev.channels[cable])
    dev.channels[cable].value = role
  if (dev.thru && document.activeElement !== dev.thru) dev.thru.value = wire
}
function receive(d) {
  if (mask !== d[5]) route(d[5])
  if (expected !== undefined) gaps += (256 + d[4] - expected) & 255
  expected = (d[4] + 1) & 255
  lamps.set(d.subarray(8, 16), (d[4] & 15) * 8)
  if (d[7] === 127 && d[16] === 72) {
    $('bridge').hidden = !(d[6] & 24)
    $('direct').hidden = $('bridge').hidden
    usbReport(d.subarray(16, 32))
  }
  const note = d[7] & 127
  if (note < 40)
    names[(4 - (note >> 3)) * 8 + (note % 8)] =
      d[7] & 128 ? new TextDecoder().decode(d.subarray(16, 32)).split('\0')[0] : null
  if (mask & 1 && (d[4] & 15) === 15) {
    panel.paint(lamps, true)
    ports.feedback(lamps)
  }
  const view = new DataView(d.buffer, d.byteOffset + 32, 96)
  for (let i = 0; i < 48; i++) {
    pcm[index++] = view.getInt16(2 * i, true)
    if (index === pcm.length) {
      const on = !muted && context?.state === 'running'
      const played = playPCM(
        pcm,
        48000,
        on ? context : null,
        gain,
        next,
        () => (on ? context.currentTime : performance.now() / 1000),
        0.025,
      )
      next = played.next
      peak = Math.max(peak, played.peak)
      if (played.late) gaps++
      index = 0
    }
  }
  if (performance.now() - stamp > 125) {
    $('level').style.width = Math.min(100, (100 * peak) / 32767) + '%'
    $('format').textContent = '48 kHz · PCM16'
    $('gaps').textContent = gaps + ' gaps · mono monitor'
    $('keys').textContent = d[6] & 1 ? 'USB MIDI connected' : 'No USB MIDI input'
    const bridge = (d[6] >> 3) & 3
    $('bridge').hidden = !bridge
    $('bridge').textContent = [
      bridge === 1 ? 'USB MIDI · Rack events → PC' : 'USB MIDI · Notes → PC on channel 1',
      d[6] & 32 ? 'PC → hub MIDI output' : 'No writable MIDI port on the hub',
      d[6] & 64 ? 'MIDI queue overflow detected' : '',
    ]
      .filter(Boolean)
      .join(' · ')
    $('card').textContent =
      d[6] & 4 ? 'USB stream fault' : d[6] & 2 ? 'USB audio active' : 'External DAC optional'
    peak = 0
    stamp = performance.now()
  }
  link.last = performance.now()
}
function ingest(bytes) {
  const join = new Uint8Array(pending.length + bytes.length)
  join.set(pending)
  join.set(bytes, pending.length)
  let at = 0
  while (at + 128 <= join.length) {
    if (
      join[at] === 77 &&
      join[at + 1] === 77 &&
      join[at + 2] === 82 &&
      join[at + 3] === 49 &&
      join[at + 5] < 16
    ) {
      receive(join.subarray(at, at + 128))
      at += 128
    } else at++
  }
  pending = join.slice(at)
}
async function disconnect(l) {
  if (!l || link !== l) return
  link = null
  clearInterval(l.timer)
  ports?.dispose()
  ports = null
  devices.clear()
  $('usbRoutes').replaceChildren()
  $('devices').hidden = true
  apcEvents.clear()
  $('apc').releaseAll?.()
  $('controller').hidden = $('satellites').hidden = true
  $('state').textContent = 'Disconnected'
  $('connect').disabled = true
  $('sound').disabled = $('panic').disabled = true
  if (gain) gain.gain.value = 0
  muted = true
  $('sound').textContent = 'Enable sound'
  $('level').style.width = '0%'
  $('bridge').hidden = true
  $('keys').textContent = 'MIDI input'
  $('card').textContent = 'USB audio output'
  $('format').textContent = 'Awaiting stream'
  $('gaps').textContent = '48 kHz · mono monitor'
  try {
    await l.reader?.cancel()
  } catch {}
  l.reader?.releaseLock()
  l.writer?.releaseLock()
  try {
    await l.port.close()
  } catch {}
  $('connect').textContent = 'Connect board'
  $('connect').disabled = false
}
$('connect').onclick = async () => {
  if (link) {
    write(14, [176, 123, 0])
    await disconnect(link)
    return
  }
  report('')
  if (!navigator.serial)
    return report('Use a desktop browser with Web Serial on HTTPS or localhost.')
  $('connect').disabled = true
  try {
    const port = await navigator.serial.requestPort()
    await prepareStage(standard, true)
    panel ??= mountPanel(
      $('apc'),
      $('labels'),
      $('nav'),
      (bus, bytes) => apcEvents.receive(localOwner, bus, bytes),
      ({ bpm, hint }) => {
        $('bpm').textContent = bpm + ' BPM'
        $('hint').textContent = hint
      },
      (model) => {
        names.forEach((v, i) => {
          if (v != null) model.labels[i] = v
        })
        if (names.includes('Solo'))
          model.hint = 'Choose Solo or Layer, then tap a sound. Use Chain for multiple inserts.'
      },
    )
    await port.open({ baudRate: 115200, bufferSize: 65536 })
    const l = (link = { port, last: performance.now() })
    l.reader = port.readable.getReader()
    l.writer = port.writable.getWriter()
    await port.setSignals?.({ dataTerminalReady: true })
    pending = new Uint8Array()
    mask = expected = undefined
    index = next = gaps = stamp = peak = 0
    lamps.fill(0)
    names = []
    $('state').textContent = 'Waiting for MMR1'
    $('connect').textContent = 'Disconnect'
    $('connect').disabled = false
    heartbeat()
    l.timer = setInterval(() => {
      if (link !== l) return
      heartbeat()
      if (performance.now() - l.last > 3500) {
        report(
          'No performance stream. Check the installed UF2 and the PC connection (PiZero J1 or WS34641 port 6).',
        )
        disconnect(l)
      }
    }, 800)
    while (link === l) {
      const { done, value } = await l.reader.read()
      if (done || link !== l) break
      ingest(value)
    }
    await disconnect(l)
  } catch (e) {
    if (e.name !== 'NotFoundError') report(e.message)
    await disconnect(link)
    $('connect').disabled = false
  }
}
$('sound').onclick = async () => {
  try {
    if (!context) {
      context = new AudioContext({ latencyHint: 'interactive' })
      gain = context.createGain()
      gain.gain.value = 0
      gain.connect(context.destination)
    }
    await context.resume()
    muted = !muted
    next = 0
    gain.gain.setTargetAtTime(muted ? 0 : 0.6, context.currentTime, 0.004)
    $('sound').textContent = muted ? 'Enable sound' : 'Mute sound'
  } catch (e) {
    report(e.message)
  }
}
function panic() {
  $('apc').releaseAll?.()
  write(15, [176, 123, 0])
}
$('panic').onclick = panic
window.addEventListener('keydown', (e) => {
  if (e.key === 'Escape') panic()
})
window.addEventListener('pagehide', () => {
  write(14, [176, 123, 0])
  disconnect(link)
})
