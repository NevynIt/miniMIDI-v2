import { merge, satellites } from './stage-links.mjs'
import { ports } from './stage-standard.mjs'
const $ = (id) => document.getElementById(id)
const descriptions = {
  mpkMini3:
    'MPC program · knobs 1–8 use CC 70–77. Use note mode for the pads. For separate drums, set the keyboard to channel 1 and pads to 10 in the Akai editor.',
  microFreak:
    'CC 23 is the MicroFreak cutoff control. Choose a destination below to use it on your rack.',
  circuitTracks:
    'Match the transmit channel in Circuit Tracks Setup View. Enable Note TX and, for knobs, CC TX.',
  pads8: 'Pad velocity passes through. Match each knob to the CC number in your controller preset.',
  midiKeys: 'Accepts notes, velocity and CC from a keyboard or controller.',
}
function select(label, entries, value, change) {
  const field = document.createElement('label')
  field.append(label)
  const el = document.createElement('select')
  for (const [id, title] of entries) el.add(new Option(title, id))
  el.value = value
  el.onchange = () => change(el.value)
  field.append(el)
  return field
}
const channels = Array.from({ length: 17 }, (_, i) => [i, i ? 'Ch ' + i : 'All'])
const ccs = Array.from({ length: 120 }, (_, i) => [i, 'CC ' + i])
// Persist ordinary RackModel parameters and CC nodes, never browser IDs.
export function mappingEditor(catalogue, music, synth, host, invalidate, settings) {
  const box = document.createElement('div')
  box.className = 'midiEditor'
  const { ports, bindings } = settings
  const modules = [...catalogue.sounds, ...catalogue.effects]
  const splitAvailable = () =>
    synth && music.surfaces.includes('mpkMini3') && music.sounds.some((k) => k !== 'sound.kit')
  const split = () => !!(splitAvailable() && ports.mpkMini3?.kit)
  const melodies = () => music.sounds.filter((k) => !split() || k !== 'sound.kit')
  function targets() {
    return synth
      ? modules.filter(
          (t) =>
            melodies().slice(0, music.registers).includes(t.key) ||
            music.effects.includes(t.key) ||
            (split() && t.key === 'sound.kit'),
        )
      : []
  }
  function draw() {
    box.replaceChildren()
    const selected = catalogue.surfaces.filter((t) => t.usbMidi && music.surfaces.includes(t.key))
    for (const t of selected) {
      const settings = (ports[t.key] ??= { channel: 0, cc: t.cc })
      const group = document.createElement('fieldset')
      const title = document.createElement('legend')
      title.textContent = t.name
      const help = document.createElement('p')
      help.textContent = descriptions[t.key] || ''
      group.append(
        title,
        help,
        select('Receive ', channels, settings.channel, (v) => {
          settings.channel = +v
          invalidate()
        }),
        select('Surface value ', ccs, settings.cc, (v) => {
          settings.cc = +v
          invalidate()
        }),
      )
      if (t.key === 'mpkMini3' && splitAvailable()) {
        const toggle = document.createElement('label')
        toggle.className = 'mpkSplit'
        const check = document.createElement('input')
        check.type = 'checkbox'
        check.id = 'mpkKit'
        check.checked = split()
        check.onchange = () => {
          settings.kit = check.checked
          invalidate()
          draw()
        }
        toggle.append(check, 'Route pads to Kit and keys to the other sounds')
        group.append(toggle)
        if (split()) {
          group.querySelector('select').disabled = true
          group.querySelector('select').value = '1'
          const routing = document.createElement('p')
          routing.textContent =
            'Adds the Kit generator if needed. Channel 10 bypasses Steps and MIDI tools. All sounds share the audio effects.'
          group.append(routing)
        }
      }
      box.append(group)
    }
    if (synth && melodies().length > 1) {
      const picks = Array.from({ length: Math.min(4, melodies().length) }, (_, i) => [
        i + 1,
        i + 1 + ' · ' + (i === 0 ? 'solo only' : 'up to ' + (i + 1) + ' layers'),
      ])
      const limit = select(
        'Simultaneous sound registers ',
        picks,
        Math.min(music.registers, picks.length),
        (v) => {
          music.registers = +v
          invalidate()
          draw()
        },
      )
      limit.querySelector('select').id = 'registerCount'
      box.prepend(limit)
    }
    const choices = targets()
    if (!choices.length || (!host && !selected.length)) return
    const section = document.createElement('details')
    const summary = document.createElement('summary')
    summary.textContent = 'Map MIDI knobs to the rack'
    section.append(summary)
    const tip = document.createElement('p')
    tip.textContent =
      'Up to eight MIDI CC modules. Match CC and channel across the selected inputs. Use separate channels for devices that send the same CC. Each destination can have one writer.'
    section.append(tip)
    const parameters = choices.flatMap((t) =>
      t.parameters.map((pin) => [
        t.key + '|' + pin,
        (melodies().length > 1 && melodies().includes(t.key)
          ? 'Register ' + (1 + melodies().indexOf(t.key))
          : t.name) +
          ' · ' +
          pin,
      ]),
    )
    const table = document.createElement('div')
    const redraw = () => {
      table.replaceChildren()
      for (let i = 0; i < 8; i++) {
        const row = (bindings[i] ??= { channel: 0, cc: i + 1, to: '' })
        if (!row.edited && !row.to) row.cc = music.surfaces.includes('mpkMini3') ? 70 + i : 1 + i
        if (!parameters.some(([k]) => k === row.to)) row.to = ''
        const line = document.createElement('div')
        line.append(
          select('Knob ' + (i + 1), ccs, row.cc, (v) => {
            row.edited = true
            row.cc = +v
            invalidate()
          }),
          select('Channel', channels, row.channel, (v) => {
            row.channel = +v
            invalidate()
          }),
          select(
            'Destination',
            [
              ['', 'Off'],
              ...parameters.filter(([key]) => !bindings.some((b) => b !== row && b.to === key)),
            ],
            row.to,
            (v) => {
              row.to = v
              invalidate()
              redraw()
            },
          ),
        )
        table.append(line)
      }
    }
    redraw()
    section.open = bindings.some((b) => b.to)
    section.append(table)
    box.append(section)
  }
  function options() {
    const active = Object.fromEntries(
      Object.entries(ports).filter(([id]) => music.surfaces.includes(id)),
    )
    const cables = bindings
      .filter((b) => b.to && targets().some((t) => b.to.startsWith(t.key + '|')))
      .map(({ cc, channel, to }) => {
        const [module, pin] = to.split('|')
        return { cc, channel, module, pin }
      })
    return { ports: active, bindings: cables, mpkKit: split() }
  }
  return { box, draw, options }
}

export function webMidi(player, audio, controls, wake, host, report, outputEnabled) {
  const elements = (id) => $('web-' + id)
  const apc = player.grid
  $('web-apc').hidden = !apc
  $('web-midi').textContent = 'Connect Web MIDI'
  $('web-ports').hidden = true
  $('web-traffic').textContent = ''
  const list = $('web-extra')
  list.replaceChildren()
  const extra = []
  const inputs = new Map()
  const physical = {}
  const groups = new Map()
  for (const port of player.midiInputs) {
    if (!groups.has(port.module)) groups.set(port.module, [])
    groups.get(port.module).push(port)
  }
  for (const sources of groups.values()) {
    const [port] = sources
    if (['apc', 'apcMk2', 'lcd', 'webSurface'].includes(port.module)) continue
    const label = document.createElement('label')
    const select = document.createElement('select')
    select.dataset.input = port.module
    const name = RackModel.types[port.module].name
    const channels = sources.map((p) => p.channel).filter(Boolean)
    label.append(name + (channels.length ? ' · Ch ' + channels.join(' + ') : ''), select)
    list.append(label)
    const input = merge((_, [s, n, v]) => {
      const channel = 1 + (s & 15)
      const filtered = !sources.some((p) => !p.channel || p.channel === channel)
      $('web-traffic').textContent =
        name +
        ' · Ch ' +
        channel +
        ' · ' +
        ({
          128: 'Note ',
          144: 'Note ',
          160: 'Pressure ',
          176: 'CC ',
          192: 'Program ',
          208: 'Pressure ',
          224: 'Bend ',
        }[s & 240] ?? 'System ') +
        n +
        ' · ' +
        v +
        (filtered ? ' · filtered' : '')
      if (s >= 240)
        $('web-traffic').textContent =
          name +
          ' · ' +
          ({ 242: 'Song position', 248: 'Clock', 250: 'Start', 251: 'Continue', 252: 'Stop' }[s] ||
            'System')
      if (!controls.strict) {
        report('Choose Wizard rack or Editor → rack for external rack inputs.')
        return
      }
      if (!audio.scope()) wake()
      if (audio.scope())
        for (const source of s >= 240 ? sources.slice(0, 1) : sources) audio.midi(source, s, n, v)
    })
    inputs.set(port.module, input)
    extra.push({ select, receive: (...bytes) => input.receive(physical, 0, bytes) })
  }
  if (!extra.length && !apc)
    list.textContent = 'Choose Generic USB MIDI in Music to add a controller input.'
  function send(cable, bytes) {
    if (!audio.scope()) wake()
    audio.surface()?.send(cable, bytes)
  }
  const panel = apc ? merge(send) : null
  function resetPhysical() {
    for (const input of inputs.values()) input.release(physical)
    panel?.release(physical)
  }
  const io = host
    ? ports(elements, (port, bytes) => panel?.receive(physical, port, bytes), report, {
        apc,
        extra,
        direct: player.direct,
        reset: resetPhysical,
        connect: 'Connect Web MIDI',
      })
    : null
  const tabs = satellites(inputs, panel, outputEnabled, wake, report, host)
  const out = merge((_, bytes) => {
    io?.sendMidi(bytes)
    tabs.outputMidi(bytes)
  })
  const writers = new Set()
  const transport = {
    active: () => tabs.active() || io?.connected(),
    local: (port, bytes) => panel?.receive(panel, port, bytes),
    feedback(m, d, v) {
      io?.feedback(m, d, v)
      tabs.feedback(m, d, v)
    },
    output(bytes, port) {
      writers.add(port)
      out.receive(port, 0, bytes)
    },
    reset() {
      for (const port of writers) out.release(port)
      io?.releaseOutput()
      for (const input of inputs.values()) input.clear()
      panel?.clear()
    },
    dispose() {
      tabs.dispose()
      io?.dispose()
    },
  }
  audio.attach(transport)
  return transport
}
