import { duet, performanceEvents } from './duet.js'
import { moduleFor } from './engine.js'
import {
  Machine,
  BLOCK,
  cc,
  control,
  noteOn,
  noteOff,
  trigger,
  keyName,
  panic,
  describe,
  byteHex,
  shortLength,
} from './machine.js'
import { Tape, beginBranch, append, PERIOD, LIMIT } from './tape.js'
import { generate, paint, wav, spectrum } from './audio.js'
import { hex } from './bytes.js'

const $ = (id) => document.getElementById(id)
const num = (x) => (Number.isFinite(x) ? String(+x.toPrecision(6)) : '—')
const opt = (label, value) => new Option(label, value)
const equal = (a, b) => a.length === b.length && a.every((x, i) => x === b[i])
const el = (tag, text, cls) => {
  const a = document.createElement(tag)
  if (text != null) a.textContent = text
  if (cls) a.className = cls
  return a
}
const button = (text, action) => {
  const a = el('button', text)
  a.onclick = wrap(action)
  return a
}
const msg = (s = '') => {
  $('message').textContent = s
  $('message').hidden = !s
}
const state = (s, on = false) => {
  $('state').textContent = s
  $('state').dataset.on = on ? 'yes' : 'no'
}
const wrap =
  (fn) =>
  async (...args) => {
    try {
      await fn(...args)
    } catch (e) {
      msg(e.message)
      console.error(e)
    }
  }
const on = (id, fn, event = 'click') => $(id).addEventListener(event, wrap(fn))
const toggle = (id) => {
  const active = $(id).ariaPressed !== 'true'
  $(id).ariaPressed = String(active)
  return active
}
const download = (name, blob) => {
  const a = el('a')
  a.href = URL.createObjectURL(blob)
  a.download = name
  a.click()
  setTimeout(() => URL.revokeObjectURL(a.href), 3000)
}
const load = async (file) => {
  const r = await fetch(new URL('./examples/' + file, import.meta.url))
  if (!r.ok) throw Error('Missing ' + file)
  return r.text()
}
let m,
  mod,
  profile = 'FLOAT32',
  src,
  rate = 48000,
  rev = 0,
  ctx,
  node,
  stream,
  source,
  clip,
  scopes,
  paused = false
let tape,
  watches = [],
  stops = [],
  selected = 0,
  cell = [0, -1, 0],
  follow = true,
  raw = false,
  fine = false,
  log = false
let changes = [],
  voices = [],
  pendingSeek,
  initial = [],
  dirty = false,
  eventSerial = 0
let library = [],
  partKey = '',
  monitorTimer = 0,
  previewTimer = 0,
  zoom = false,
  detail
const colors = ['#89edc4', '#ffbf78', '#bfafff', '#7ec4ff', '#ef9dbe', '#cbe77d']
const post = (cmd, extra = {}) => node?.port.postMessage({ cmd, ...extra })
const settings = () => ({
  debug: $('mode').value === 'debug',
  arm: $('arm').ariaPressed === 'true',
  seconds: +$('duration').value,
  stops,
  watches,
})
function configure(clear = false) {
  m.rules(stops)
  post('settings', { ...settings(), clear })
}
function active(value) {
  $('play').disabled = value && !paused
  $('play').textContent = paused ? '▶ Resume' : '▶ Play'
  $('stop').disabled = !value
  $('pause').disabled = !value || paused
  $('capture').disabled = paused
  state(paused ? 'Paused' : value ? ($('mode').value === 'debug' ? 'Debugging' : 'Live') : 'Ready', value)
}
async function example() {
  const name = $('example').value
  const packages =
    name === 'duet'
      ? duet(...(await Promise.all(['ensemble.rack', 'keys.rack'].map(load))))
      : name === 'pair'
        ? await Promise.all(['modulator.rack', 'carrier.rack'].map(load))
        : name === 'pluck'
          ? [await load('keys.rack')]
          : name === 'fault'
            ? [
                '@part Broken - mute\n' + (await load('runaway.dsp')),
                '@part Test - mix\n' + (await load('click.dsp')),
              ]
            : [await load(name + '.rack')]
  if (name === 'harmony' && new URLSearchParams(location.search).get('sound') === 'glass') {
    // Reuse the same authored filter. Swap only the parts that render its chord.
    const glass = await load('ensemble.rack')
    const voices = glass.slice(glass.indexOf('@part Pulse'))
    packages[0] = packages[0].replace(/@part Chimes[\s\S]*?(?=@route )/, voices + '\n')
  }
  if (name === 'prism') {
    const route = new URLSearchParams(location.search).get('fm')
    if (['1', '5', '32'].includes(route))
      packages[0] = packages[0].replace('native fm5,', 'native fm' + route + ',')
  }
  if (name === 'duo' && new URLSearchParams(location.search).get('policy') === 'drop')
    packages[0] = packages[0].replace(' oldest ', ' drop ')
  $('source').value =
    name === 'track' ? 'demo' : name === 'vocal' ? 'voice' : name === 'clock' ? 'tone' : 'off'
  await install(packages, $('profile').value, true, name)
}
async function install(packages, mode = $('profile').value, reset = true, exampleName = 'custom') {
  const module = await moduleFor(mode)
  const candidate = new Machine(module, rate, packages)
  const newSource = packages.every((p) => typeof p === 'string')
    ? packages.join('\n@package\n')
    : candidate.source
  if (node && (profile !== mode || reset)) await stopAudio()
  clearTimeout(previewTimer)
  cancelAnimationFrame(pendingSeek)
  offline = new Machine(module, rate, [candidate.image], false)
  clean = offline.snapshot()
  m = candidate
  mod = module
  profile = mode
  src = newSource
  $('profile').value = mode
  $('example').value = exampleName
  $('code').value = src
  dirty = false
  $('draft').textContent = ''
  initial = []
  stops = []
  changes = []
  partKey = ''
  voices = []
  watches = []
  if (m.buses.length) {
    const b = m.buses.find((b) => b.id === 2) || m.buses[0]
    watches.push({ cell: [-1, b.id, 0] })
  }
  selected = m.midiParts[0] ?? m.parts.find((p) => p.group >= 0)?.i ?? 0
  midiSetup()
  const meter = m.parts[selected].regs.find(
    (r) => r.type === '.meter' || r.name === 'env' || r.name === 'level',
  )
  cell = [selected, -1, meter?.id ?? 0]
  watches.push({ cell: cell.slice() })
  if (exampleName === 'duet') watches.push({ cell: [7, -1, 5] }, { cell: [-1, 4, 2] })
  follow = true
  $('part').replaceChildren(...m.parts.map((p) => opt(p.label, p.i)))
  $('part').value = selected
  buildPath()
  buildControls()
  configure()
  mock()
  if (node) {
    paused = false
    postInstall()
    drawScope()
  }
  active(!!node)
  const warnings = []
  for (const bus of m.buses) {
    const writers = m.parts.filter(
      (p) =>
        p.buffers.some((b) => b.global && b.id === bus.id) &&
        p.code.some(
          (c) =>
            new RegExp(
              '^(copy|clear|mix|gain|biquad) b' + bus.id + '(,|$)|^sel i[0-7], b' + bus.id + '$',
            ).test(c.op) &&
            (!c.op.startsWith('sel') ||
              p.code.some((k) => k.op.startsWith('store ' + c.op.slice(4, 6) + ','))),
        ),
    )
    if (writers.length > 1)
      warnings.push(
        'B' + bus.id + ' has ' + writers.length + ' possible writers. Later parts see earlier writes.',
      )
  }
  msg(
    exampleName === 'duet'
      ? 'Listen plays the recorded duet. Play or Connect MIDI to perform it yourself. Glass on channel 1 · Pluck on channel 2.'
      : exampleName === 'pulse'
        ? 'Preview trace plays a chord coloured by the emitted CC74. Pulse itself sends MIDI only.'
        : warnings.join(' '),
  )
}
on('configure', () => {
  $('policies').hidden = !$('policies').hidden
})
function policies() {
  const target = $('policies')
  target.replaceChildren()
  const lines = src.split('\n'),
    forms = []
  lines.forEach((s, i) => {
    if (!s.startsWith('@instrument ')) return
    const params = s.trim().split(/\s+/),
      row = el('div', null, 'row')
    row.append(el('strong', params[1]))
    for (const [k, name, limit] of [
      [2, 'Voices', 16],
      [5, 'Steal'],
      [6, 'Ch', 16],
      [7, 'Port', 255],
    ]) {
      const label = el('label', name)
      const input = el(limit ? 'input' : 'select')
      if (limit) Object.assign(input, { type: 'number', min: k === 2 ? 1 : 0, max: limit })
      else input.append(opt('Oldest', 'oldest'), opt('Drop new', 'drop'))
      input.value = params[k]
      input.oninput = () => (params[k] = input.value)
      label.append(input)
      row.append(label)
    }
    const label = el('label', 'Always on'),
      check = el('input')
    check.type = 'checkbox'
    check.checked = params[8] === 'always'
    label.append(check)
    row.append(label)
    forms.push(() => {
      lines[i] = params.slice(0, 8).join(' ') + (check.checked ? ' always' : '')
    })
    target.append(row)
  })
  $('configure').hidden = !forms.length
  if (!forms.length) {
    target.hidden = true
    return
  }
  target.append(
    button('Apply voices', async () => {
      if (dirty) throw Error('Apply your assembly draft before changing the voice layout.')
      for (const f of forms) f()
      await install([lines.join('\n')], profile, false)
      target.hidden = true
    }),
    el('samp', '  Zero accepts all channels or ports.'),
  )
}
function buildPath() {
  policies()
  const path = $('path')
  path.replaceChildren()
  for (const p of m.parts.filter((p) => !p.voice)) {
    if (path.childNodes.length) path.append(el('span', '→'))
    const text = p.name + (p.group < 0 ? '' : ' × ' + m.parts.filter((a) => a.def === p.def).length)
    const b = button(text, () => pick(p.i))
    b.dataset.def = p.def
    path.append(b)
    for (const bus of p.buffers.filter((b) => b.global)) {
      const b = button('B' + bus.id + ' · ' + bus.name, () => {
        pick(p.i)
        setCell([-1, bus.id, 0])
      })
      path.append(b)
    }
    if (p.mix) path.append(el('span', '↗ out'))
  }
  $('instruments').replaceChildren()
  for (const p of m.parts.filter((p) => p.group >= 0 && p.voice === 0)) {
    if ($('instruments').querySelector('[data-group="' + p.group + '"]')) continue
    const row = el('div', null, 'voiceRow')
    row.dataset.group = p.group
    row.append(el('b', p.instrument))
    for (const v of m.parts.filter((q) => q.def === p.def)) {
      const b = button('—', () => {
        pick(v.i)
        setCell([-1, v.bus, v.base])
      })
      b.id = 'voice' + v.i
      b.title = 'Voice ' + (v.voice + 1) + ' · B' + v.bus + '[' + v.base + '…' + (v.base + 2) + ']'
      row.append(b)
    }
    row.append(el('samp', 'B' + p.bus + ' · Ch ' + (p.channel || 'all')))
    $('instruments').append(row)
  }
  if (!$('instruments').children.length) {
    const row = el('div', null, 'voiceRow')
    row.append(
      el('b', 'Free parts'),
      button('Attack', () => send(trigger(1))),
      button('Release', () => send(trigger(2))),
      button('Stop hook', () => send(trigger(3))),
      el('samp', 'Add an instrument to allocate notes.'),
    )
    $('instruments').append(row)
  }
}
function updateVoices(data) {
  voices = data
  for (const p of m.parts) {
    const b = $('voice' + p.i)
    if (!b) continue
    const [mode, key] = data[p.i] || [0, -1]
    b.textContent = mode < 0 ? 'Fault' : mode && key >= 0 ? keyName(key) : '· ' + (p.voice + 1)
    b.dataset.v = mode
  }
  for (const b of $('keys').children)
    b.classList.toggle(
      'held',
      data.some(([mode, key]) => mode > 0 && mode < 3 && key === +b.dataset.key),
    )
  const failed = data.flatMap(([mode], i) => (mode < 0 ? [m.parts[i].label] : []))
  if (failed.length) state('Disabled · ' + failed.join(', '))
}
function buildControls() {
  let previewDef = -1
  const root = $('controls')
  root.replaceChildren()
  for (const p of m.parts.filter((p) => p.voice === 0)) {
    for (const r of p.regs.filter((r) => r.type === '.param')) {
      const row = el('div'),
        id = p.def + '-' + r.id
      const slider = el('input'),
        out = el('output'),
        desc = el('small')
      const coarse = !fine && r.cc !== '-'
      row.append(el('strong', p.name + ' / ' + r.name), out, slider, desc)
      slider.type = 'range'
      slider.min = coarse ? 0 : r.lo
      slider.max = coarse ? 127 : r.hi
      slider.step = coarse ? 1 : 'any'
      slider.setAttribute('aria-label', p.name + ' ' + r.name)
      const change = (value) => send(coarse ? cc(+r.cc, value) : control(p.def, r.id, value))
      slider.oninput = () => change(+slider.value)
      const exact = el('input')
      if (!coarse) {
        Object.assign(exact, { type: 'number', step: 'any', min: r.lo, max: r.hi })
        exact.setAttribute('aria-label', p.name + ' ' + r.name + ' exact')
        exact.onchange = () => change(Math.min(r.hi, Math.max(r.lo, +exact.value)))
        row.append(exact)
      }
      row.update = (value, position, coefficient) => {
        let nearest = 0
        for (let i = 1; i < 128; i++)
          if (Math.abs(r.positions[i] - value) < Math.abs(r.positions[nearest] - value)) nearest = i
        const k = position ?? nearest
        if (r.unit === 't60' && coefficient == null) {
          // Use the same portable conversion as the worklet in a separate preview VM.
          if (previewDef !== p.def) {
            m.build(p.bytes, rate)
            previewDef = p.def
          }
          m.f.control(r.id, value)
          coefficient = m.f.factor(r.id)
        }
        slider.value = coarse ? k : value
        exact.value = value
        out.textContent = num(value) + ' ' + (r.unit === 't60' ? 's' : r.unit)
        desc.textContent =
          (r.cc === '-' ? '' : 'CC' + r.cc + ' · ' + (position == null ? '≈' : '') + k + ' → ') +
          (r.curve || 'linear') +
          ' → R' +
          r.id +
          (r.unit === 't60' ? ' × ' + coefficient.toFixed(8) : '')
      }
      row.id = 'ctrl' + id
      if (node && !paused && r.live) row.update(...r.live)
      else row.update(r.initial)
      root.append(row)
    }
  }
  if (!root.children.length) root.append(el('samp', 'No external parameters.'))
}
function controlsAtCursor() {
  const positions = new Map()
  for (let i = 0; i <= tape.index; i++) {
    const b = tape.blocks[i]
    const events = i === tape.index ? tape.eventsAt(i).slice(0, m.f.rackPosition(3)) : tape.eventsAt(i)
    for (const e of events) if (e[1] === 2) positions.set(e[4], e[5])
  }
  for (const p of m.parts.filter((p) => p.voice === 0))
    for (const r of p.regs.filter((r) => r.type === '.param')) {
      let pos = positions.get(+r.cc)
      const v = m.read([p.i, -1, r.id])
      if (pos != null && Math.abs(v - r.positions[pos]) > (r.hi - r.lo) * 0.00004) pos = null
      $('ctrl' + p.def + '-' + r.id).update(v, pos, m.f.partFactor(p.i, r.id))
    }
}
const deferred = []
function send(e, time) {
  if (!m) return
  if (paused) {
    // Retain releases that arrived while there was no audio clock to consume them.
    if (
      [1, 3, 6].includes(e[1]) ||
      (e[1] === 7 && (e[6] & 240) === 144 && !e[5]) ||
      (e[1] === 2 && [64, 120, 123].includes(e[4]))
    ) {
      if (deferred.length >= 128) deferred.splice(0, deferred.length, panic)
      else deferred.push(e)
    }
    return
  }
  $('event').textContent = describe(e)
  if (e[1] === 2 || e[1] === 4) {
    initial = initial.filter(
      (a) =>
        !(a[1] === e[1] && a[2] === e[2] && a[3] === e[3] && a[4] === e[4] && (a[1] !== 4 || a[5] === e[5])),
    )
    if (e[1] === 4 || ![64, 120, 123].includes(e[4])) initial.push(e)
    if (initial.length > 112) initial.shift()
    for (const p of m.parts.filter((p) => p.voice === 0)) {
      if (
        e[1] === 2 &&
        ((p.channel > 0 && e[3] && p.channel !== e[3]) || (p.port > 0 && e[2] && p.port !== e[2]))
      )
        continue
      for (const r of p.regs.filter(
        (r) => r.type === '.param' && (e[1] === 2 ? r.cc === String(e[4]) : p.def === e[4] && r.id === e[5]),
      )) {
        const value = e[1] === 2 ? r.positions[e[5]] : e[6]
        r.live = [value, e[1] === 2 ? e[5] : null]
        $('ctrl' + p.def + '-' + r.id).update(...r.live)
      }
    }
    if (!node) {
      clearTimeout(previewTimer)
      previewTimer = setTimeout(() => {
        if (!node) mock()
      }, 130)
    }
  }
  const when =
    ctx && Number.isFinite(time)
      ? Math.round((ctx.currentTime + (time - performance.now()) / 1000) * rate) + BLOCK * 2
      : 0
  post('event', { e, when })
}
// Synchronous preview, zoom and export share a scratch VM. Each operation
// restores its own starting point, leaving the paused machine untouched.
let offline, clean
function mock() {
  const engine = offline
  engine.restore(clean)
  const blocks = []
  const synthetic = $('source').value
  const data =
    synthetic === 'wav' && clip
      ? Array.from({ length: Math.min(clip.numberOfChannels, 2) }, (_, i) => clip.getChannelData(i))
      : generate(synthetic, rate)
  const instrument = m.parts.some((p) => p.group >= 0)
  const first = m.parts.find((p) => p.group >= 0)
  const port = first?.port > 0 ? first.port : 1,
    ch = first?.channel || 1
  const keys = [60, 64, 67, 71, 74, 79]
  const score = $('example').value === 'duet' ? performanceEvents() : null
  const kind = $('example').value
  const length = score
    ? 3450
    : Math.ceil(((kind === 'vocal' || kind === 'harmony' ? 1.25 : 0.55) * rate) / BLOCK)
  for (let i = 0; i < length; i++) {
    const events = i ? [] : [...initial, trigger(1)]
    if (score) events.push(...(score.get(i) || []))
    else if (kind === 'clock') {
      if (!i) events.push([0, 7, 1, 0, 0, 0, 250], noteOn(60, 106, 2))
      if (i < 105 && i % 5 === 0) events.push([0, 7, 1, 0, 0, 0, 248])
      if (i === 105) events.push([0, 7, 1, 0, 0, 0, 252])
    } else if (kind === 'harmony') {
      if (i === 0) events.push(noteOn(60))
      if (i === 90) events.push(noteOn(67))
      if (i === 170) events.push(cc(1, 127, 1, 1))
      if (i === 255) events.push(noteOff(60))
      if (i === 350) events.push(noteOff(67))
    } else if (kind === 'vocal') {
      if (i === 0) events.push(noteOn(60))
      if (i === Math.floor((0.88 * rate) / BLOCK)) events.push(noteOff(60))
    } else if (kind === 'pulse') {
      // Autonomous. No test notes.
    } else if (kind === 'strum') {
      if (!i) events.push(...[60, 64, 67].map((k) => noteOn(k)))
      if (i === 85) events.push(noteOff(64), noteOn(63))
      if (i === 5 || i === 95) events.push(noteOn(48, 108, 2))
      if (i === 62 || i === 160) events.push(noteOff(48, 2))
      if (i === 190) events.push(...[60, 63, 67].map((k) => noteOff(k)))
    } else if (kind === 'highest') {
      if (!i) events.push(...[60, 64, 67].map((k) => noteOn(k)))
      if ([36, 72, 108].includes(i)) events.push(noteOff([60, 64, 67][i / 36 - 1]))
    } else if (instrument || m.inputParts.length) {
      if (i % 12 === 0 && i / 12 < keys.length) events.push(noteOn(keys[i / 12], 94, port, ch))
      if (i === 110) for (const k of keys) events.push(noteOff(k, port, ch))
    }
    const input =
      synthetic === 'off' || synthetic === 'mic'
        ? []
        : data.map((x) => Float32Array.from({ length: BLOCK }, (_, k) => x[(i * BLOCK + k) % x.length]))
    const state = i % PERIOD === 0 ? engine.snapshot() : null
    engine.start(input, events)
    engine.f.rackDrive(-1, -1, 0, 0, 1)
    const b = {
      input,
      events,
      midi: engine.messages(),
      state,
      lanes: watches.map((w) => engine.read(w.cell)),
      audio: engine.audio(),
    }
    append(blocks, b, score ? 10 : 2, rate)
    if (engine.steps > 100000 || blocks.bytes > LIMIT * 0.5) break
  }
  setTape(blocks)
}
function setTape(blocks, stop) {
  parked = null
  clearAuditions()
  detail = null
  tape = new Tape(m, blocks, watches)
  for (const [i, b] of blocks.entries())
    for (const edit of b.edits || []) tape.branch.edits.push({ ...edit, i })
  changes = []
  if (stop) tape.seek(blocks.length - 1, stop.steps)
  else tape.seek(0, 0)
  if (stop) tape.status = stop.status
  render()
}

function postInstall() {
  rev++
  post('install', { image: m.image, rev, ...settings() })
  for (const e of initial) post('event', { e })
  post('event', { e: trigger(1) })
}
// A chord may arrive while the first touch is still loading the worklet.
let starting
function start() {
  if (!m) return
  return (starting ??= startAudio().finally(() => {
    starting = null
  }))
}
async function startAudio() {
  if (paused) {
    restoreLive()
    if (tape.status === 4) throw Error('Fix the fault or step back before resuming.')
    post('resume', { data: tape.resume() })
    paused = false
    for (const e of deferred.splice(0)) send(e)
    active(true)
    drawScope()
    msg()
    return
  }
  if (ctx) {
    await ctx.resume()
    return
  }
  clearTimeout(previewTimer)
  ctx = new AudioContext({ sampleRate: rate })
  try {
    await ctx.resume()
    if (ctx.sampleRate !== rate) throw Error('Session and audio sample rates differ.')
    await ctx.audioWorklet.addModule(new URL('./studio-worklet.js', import.meta.url))
    node = new AudioWorkletNode(ctx, 'studio', { outputChannelCount: [2], processorOptions: { module: mod } })
    node.onprocessorerror = () => {
      msg('Audio processor stopped. Reload with Play.')
      stopAudio()
    }
    node.port.onmessage = wrap(({ data: d }) => {
      if (d.error) throw Error(d.error)
      if (d.rev !== rev || !node) return
      if (d.midi) monitor(d.midi)
      if (d.voices) {
        if (!paused) updateVoices(d.voices)
        $('work').textContent = d.steps.toLocaleString() + ' ops / block'
        if (!paused)
          $('capacity').textContent = d.blocks + ' blocks · ' + (d.bytes / 1048576).toFixed(2) + ' MiB'
      }
      if (d.history) {
        paused = d.stopped
        setTape(d.history, d.stopped ? d : null)
        active(true)
        if (paused) $('tracePanel').scrollIntoView({ block: 'nearest' })
      }
    })
    scopes = [ctx.createAnalyser(), ctx.createAnalyser()]
    for (const a of scopes) a.fftSize = 8192
    node.connect(scopes[1])
    const gain = ctx.createGain()
    gain.gain.value = 0.45
    node.connect(gain).connect(labSound.output(ctx))
    postInstall()
    await connectAudio()
    active(true)
    drawScope()
  } catch (e) {
    await stopAudio()
    throw e
  }
}
async function stopAudio() {
  clearTimeout(previewTimer)
  deferred.length = 0
  fingers.clear()
  if (stream) stream.getTracks().forEach((x) => x.stop())
  source?.disconnect()
  node?.disconnect()
  if (node) node.port.onmessage = null
  const old = ctx
  ctx = node = stream = scopes = source = null
  paused = false
  parked = null
  $('sustain').ariaPressed = 'false'
  active(false)
  if (old) await old.close()
  if (m && tape) render()
}
async function connectAudio() {
  source?.disconnect()
  if (stream) stream.getTracks().forEach((x) => x.stop())
  stream = source = null
  if (!ctx) return
  const kind = $('source').value
  if (kind === 'off') return
  if (kind === 'mic') {
    const owner = ctx
    const mic = await navigator.mediaDevices.getUserMedia({
      audio: { autoGainControl: false, echoCancellation: false, noiseSuppression: false },
    })
    if (ctx !== owner || $('source').value !== 'mic') {
      mic.getTracks().forEach((t) => t.stop())
      return
    }
    stream = mic
    source = ctx.createMediaStreamSource(stream)
  } else {
    const audio = ctx.createBufferSource()
    if (kind === 'wav') {
      if (!clip) throw Error('Choose a WAV first')
      audio.buffer = clip
    } else {
      const data = generate(kind, rate)
      audio.buffer = ctx.createBuffer(2, data[0].length, rate)
      data.forEach((v, i) => audio.buffer.copyToChannel(v, i))
    }
    audio.loop = true
    audio.start()
    source = audio
  }
  source.connect(scopes[0])
  source.connect(node)
}
on(
  'source',
  async () => {
    if ($('source').value === 'wav') {
      $('wav').click()
      return
    }
    if (node) await connectAudio()
    else mock()
  },
  'change',
)
on(
  'wav',
  async () => {
    const file = $('wav').files[0]
    if (!file) return
    clip = await new OfflineAudioContext(2, 1, rate).decodeAudioData(await file.arrayBuffer())
    if (node) await connectAudio()
    else mock()
  },
  'change',
)
function drawScope() {
  cancelAnimationFrame(monitorTimer)
  if (!tape) return
  const live = node && !paused
  const n = log ? 8192 : 1024
  let data
  if (live) {
    data = scopes.map((a) => {
      const x = new Float32Array(8192)
      a.getFloatTimeDomainData(x)
      return x.subarray(-n)
    })
  } else {
    data = [new Float32Array(n), new Float32Array(n)]
    const start = Math.max(0, Math.min(tape.blocks.length - n / BLOCK, tape.index))
    for (let i = 0; i < n / BLOCK; i++) {
      const b = tape.blocks[start + i]
      if (!b) break
      if (b.input[0]) data[0].set(b.input[0], i * BLOCK)
      data[1].set(tape.branch.audio.get(start + i) || b.audio, i * BLOCK)
    }
  }
  paint(
    $('scope'),
    data.map((v, i) => [log ? spectrum(v) : v, i ? colors[0] : colors[1]]),
    log,
    rate,
  )
  $('signalLabel').textContent =
    (live ? 'LIVE' : 'TRACE') + ' · ' + (log ? 'Log Hz / dBFS' : ((1000 * n) / rate).toFixed(1) + ' ms')
  if (live) monitorTimer = requestAnimationFrame(drawScope)
}
on('signalMode', () => {
  log = !log
  $('signalMode').textContent = log ? 'Waveform' : 'Spectrum'
  drawScope()
})
on('play', start)
on('stop', stopAudio)
on('capture', () => {
  if (node) post('capture')
  else mock()
})
on('pause', () => {
  $('mode').value = 'debug'
  configure()
  post('pause')
})
on('arm', () => {
  toggle('arm')
  configure(true)
})
on('duration', () => configure(true), 'change')
on(
  'mode',
  () => {
    configure()
    active(!!node)
  },
  'change',
)
on('fine', () => {
  fine = toggle('fine')
  buildControls()
  if (!node || paused) controlsAtCursor()
})
on('message', () => msg())

// Port assignments are Studio I/O. Patches only see local numbers.
const assignments = new Map()
const musicNames = { 9: 'Attack', 10: 'CC', 11: 'Overflow', 12: 'Voice', 13: 'Release' }
let editEvent = null,
  lastMonitor = 0,
  parked = null
const typed = () => m.inputParts.length || m.midiParts.length
function inputOptions() {
  const names = new Map()
  for (const p of m.parts)
    p.midiIn.forEach((name, i) => {
      if (m.f.midiInfo(p.i, 0, -1, 4) & (1 << (i + 1))) return
      if (!names.has(i + 1)) names.set(i + 1, new Set())
      names.get(i + 1).add(name)
    })
  return Array.from(names, ([id, set]) => opt(id + ' · ' + [...set].join(' / '), id))
}
function bindDevices(reset = false) {
  const previous = reset ? '' : $('external').value
  $('external').replaceChildren(
    opt('Monitor only', ''),
    ...[...(midi?.outputs?.values() || [])]
      .filter((p) => p.state !== 'disconnected')
      .map((p) => opt(p.name || p.id, p.id)),
  )
  if ([...$('external').options].some((o) => o.value === previous)) $('external').value = previous
  $('portAssignments').replaceChildren()
  for (const p of midi?.inputs?.values() || []) {
    if (p.state === 'disconnected' || !$('localPort').options.length) continue
    const id = ports.get(p.id),
      field = el('select')
    field.append(...inputOptions())
    const mapped = assignments.get(id) || id
    if ([...field.options].some((o) => +o.value === mapped)) field.value = mapped
    assignments.set(id, +field.value)
    field.onchange = () => {
      releasePort(assignments.get(id))
      assignments.set(id, +field.value)
    }
    const label = el('label', (p.name || 'Device') + ' → ')
    label.append(field)
    $('portAssignments').append(label)
  }
  $('sendBatch').disabled = true
  if (!reset && tape) midiTrace()
}
function midiSetup() {
  parked = null
  $('midiPanel').hidden = $('midiTrace').hidden = !typed()
  $('eventEditor').hidden = true
  $('localPort').replaceChildren(...inputOptions())
  $('localPort').parentElement.hidden = !$('localPort').options.length
  $('localOutput').replaceChildren(
    ...m.parts.flatMap((p) => p.midiOut.map((name, i) => opt(p.label + ' · ' + name, p.i + '/' + (i + 1)))),
  )
  $('localOutput').disabled = $('external').disabled = !m.midiParts.length
  $('monitor').replaceChildren(el('samp', 'Play to monitor MIDI'))
  $('midiHint').textContent =
    {
      harmony: 'Hold C4 · move Minor past 63 · add G4 to share A4.',
      vocal: 'Hold C4 · try the two syllables or sing into the mic.',
      highest: 'Play a chord · the highest new note wins.',
      clock: 'Feed Clock into transport · tap a note on keys for depth · Stop holds the tempo.',
      split: 'Low keys use voices 1–3 · high keys use 4–6.',
      strum: 'Hold a chord on keys · tap hits on a second keyboard for rhythm.',
      pulse: 'No keys needed · Preview trace maps Pulse’s CC74 to the brightness of a chord.',
    }[$('example').value] || 'Select Debug to stop live playback on a musical event.'
  bindDevices(true)
}
function playMessages(list) {
  const port = midi?.outputs?.get($('external').value)
  if (!port || port.state === 'disconnected') return
  for (const item of list) {
    if (item.valid && item.part + '/' + item.port === $('localOutput').value)
      try {
        port.send(new Uint8Array(item.data))
      } catch (e) {
        msg(e.message)
        break
      }
  }
}
function midiLabel(item, bytes = item.data) {
  if (item.dropped) return item.dropped + ' dropped'
  const [s, a, b] = bytes,
    kind = s & 240
  if (kind === 128 || kind === 144)
    return (kind === 144 && b ? 'On ' : 'Off ') + keyName(a) + (kind === 144 && b ? ' × ' + b : '')
  if (kind === 176) return 'CC' + a + ' → ' + b
  return { 248: 'Clock', 250: 'Start', 251: 'Continue', 252: 'Stop' }[s] || bytes.map(byteHex).join(' ')
}
function badge(item, live = false) {
  const part = m.parts[item.part]
  const text =
    (item.dropped ? '' : (part.midiOut[item.port - 1] || 'P' + item.port) + ' · ') +
    (item.dropped || item.valid ? '' : 'Rejected · ') +
    midiLabel(item)
  const chip = live || item.dropped ? el('span', text) : button(text, () => goToEmit(item))
  if (!item.valid) chip.className = 'lost'
  if (!item.dropped) {
    chip.title = part.label + ' · ' + item.data.map(byteHex).join(' ') + ' · PC ' + item.pc
    if (!live) {
      chip.append(el('small', 'PC ' + item.pc))
      if (item.edit >= 0)
        chip.title += ' · was ' + midiLabel(item, item.original) + ' · edit at op ' + item.edit
    }
  }
  return chip
}
function monitor(list) {
  playMessages(list)
  if (performance.now() - lastMonitor < 60 && list.every((x) => x.data?.[0] >> 4 === 11)) return
  lastMonitor = performance.now()
  $('monitor').replaceChildren(...list.slice(-16).map((item) => badge(item, true)))
}
function review() {
  if (!paused || parked) return
  parked = { tape, steps: m.steps, status: tape.status, frame: m.part < 0 ? m.frame : -1 }
  const saved = tape
  tape = new Tape(m, saved.blocks, watches)
  tape.branches = saved.branches.map((b) => ({ ...beginBranch(), edits: b.edits.slice() }))
  tape.selected = saved.selected
  tape.seek(saved.index, parked.steps, parked.frame)
}
function restoreLive() {
  if (!parked) return
  tape = parked.tape
  tape.seek(tape.index, parked.steps, parked.frame)
  tape.status = parked.status
  parked = null
}
on('review', () => move(() => (parked ? restoreLive() : review())))
function goToEmit(item, index = tape.index) {
  review()
  move(() => {
    follow = true
    tape.seek(index, item.step)
  })
  const part = m.parts[item.part],
    line = part.code[item.pc]?.line
  const source =
    item.input >= 0 ? m.messages(0).find((e) => e.part === item.part && e.i === item.input) : null
  msg(
    part.label +
      ' · line ' +
      line +
      ' · ' +
      midiLabel(item, item.original) +
      (source ? ' · last input read · ' + midiLabel(source) : ' · generated') +
      (item.edit >= 0 ? ' · edited at op ' + item.edit : ''),
  )
}
function midiTrace() {
  if (!typed()) return
  const view = tape.messagesAt(),
    actual = m.messages()
  const preview = tape.status !== 0 && view.length > 0 && (!paused || parked)
  const rows = preview ? view : actual
  const children = []
  for (const item of rows.slice(0, 128)) {
    children.push(badge(item))
    if (item.edit >= 0)
      children.push(
        button('Edit · ' + midiLabel(item, item.original) + ' → ' + midiLabel(item), () => {
          review()
          move(() => tape.seek(tape.index, item.edit))
        }),
      )
  }
  $('messages').replaceChildren(...children)
  const actionCount = m.parts.reduce((n, p) => n + m.f.midiInfo(p.i, 1, -1, 3), 0)
  const lost = m.inputParts.reduce((n, p) => n + m.f.midiInfo(p, 0, -1, 1), 0)
  $('midiStatus').textContent =
    (preview ? 'Recorded · ' : tape.status ? 'Pending · ' : '') +
    rows.filter((x) => !x.dropped).length +
    ' output records · ' +
    actionCount +
    ' actions' +
    (lost ? ' · ' + lost + ' input drops' : '') +
    (rows.length ? ' · click a note to inspect' : '')
  $('sendBatch').disabled =
    !$('external').value ||
    (!preview && tape.status !== 0) ||
    !rows.some((x) => x.valid && x.part + '/' + x.port === $('localOutput').value)
}
function nearby(dir) {
  review()
  for (let i = tape.index + dir; i >= 0 && i < tape.blocks.length; i += dir) {
    if (tape.messagesAt(i).length || tape.eventsAt(i).some((e) => [0, 1, 2, 7].includes(e[1]))) {
      move(() => tape.seek(i))
      return
    }
  }
  render()
  msg('No more recorded MIDI in this direction.')
}
on('olderMidi', () => nearby(-1))
on('newerMidi', () => nearby(1))
on('external', () => midiTrace(), 'change')
on('localOutput', () => midiTrace(), 'change')
on('sendBatch', () => playMessages(tape.status === 0 ? m.messages() : tape.messagesAt()))
on(
  'musicKind',
  () => {
    const op = +$('musicKind').value
    $('musicCC').hidden = op !== 10
    $('musicValue').hidden = op === 11
    $('musicValue').value = op === 12 ? 1 : op === 10 ? 64 : 62
  },
  'change',
)
on('musicBreak', () => {
  const op = +$('musicKind').value,
    test = +$('musicValue').value,
    id = +$('musicCC').value
  if (
    ![test, id].every((x) => Number.isInteger(x) && x >= 0 && x <= 127) ||
    (op === 12 && (test < 1 || test > 16))
  )
    throw Error('Use MIDI values 0–127 or voice 1–16')
  rule([0, -1, op === 10 ? id : 0, -1, op, test])
})
function editInput(i, e) {
  editEvent = { index: tape.index, id: tape.blocks[tape.index].events.indexOf(e), e }
  for (const edit of tape.branch.edits)
    if (edit.i === tape.index && edit.data === e) editEvent.id = edit.event
  $('eventFrame').value = e[0]
  $('eventKey').value = e[4]
  $('eventValue').value = e[5]
  $('eventEditor').hidden = false
}
on('cancelEvent', () => {
  $('eventEditor').hidden = true
})
on('forkEvent', () => {
  const { index, id, e } = editEvent
  if (tape.index !== index || id < 0) throw Error('Select an input in this block')
  const data = e.slice()
  data[0] = +$('eventFrame').value
  data[4] = +$('eventKey').value
  data[5] = +$('eventValue').value
  if (![data[0], data[4], data[5]].every((x) => Number.isInteger(x) && x >= 0 && x <= 127))
    throw Error('Use whole values from 0 to 127')
  review()
  move(() => {
    tape.forkEvent(id, data)
    tape.audio(offline)
  })
  $('eventEditor').hidden = true
})

let midi,
  sourceId = 0
const ports = new Map(),
  connected = new Set()
function releasePort(id) {
  send([0, 3, id, 0, 0, 0, 0])
}
function midiInput(port, bytes, time) {
  if (!node || !bytes.length || bytes.length !== shortLength(bytes[0])) return
  const [status, a = 0, b = 0] = bytes,
    op = status & 240,
    ch = 1 + (status & 15)
  if (
    (status < 240 && +$('channel').value && ch !== +$('channel').value) ||
    ($('port').value !== 'all' && +$('port').value !== port)
  )
    return
  if (m.inputParts.length) port = assignments.get(port) || 1
  if (op === 144 && !b && m.inputParts.length) send([0, 7, port, ch, a, 0, status], time)
  else if (op === 144 && b) send(noteOn(a, b, port, ch), time)
  else if (op === 128 || op === 144) send([0, 1, port, ch, a, b, 0], time)
  else if (op === 176) send(cc(a, b, port, ch), time)
  else if (m.inputParts.length) send([0, 7, port, status < 240 ? ch : 0, a, b, status], time)
}
function detect() {
  const previous = $('port').value
  const available = [...midi.inputs.values()].filter((p) => p.state !== 'disconnected')
  for (const id of connected) if (!available.some((p) => ports.get(p.id) === id)) releasePort(id)
  connected.clear()
  const options = [opt('All inputs', 'all')]
  for (const p of available) {
    if (!ports.has(p.id)) {
      if (sourceId === 254) continue
      ports.set(p.id, ++sourceId)
    }
    const id = ports.get(p.id)
    connected.add(id)
    p.onmidimessage = (e) => midiInput(id, e.data, e.timeStamp)
    options.push(opt(id + ' · ' + (p.name || 'MIDI'), id))
  }
  $('port').replaceChildren(...options)
  if (options.some((o) => o.value === previous)) $('port').value = previous
  bindDevices()
  $('connect').textContent = connected.size ? 'MIDI · ' + connected.size + ' connected' : 'No MIDI devices'
}
on('connect', async () => {
  if (!navigator.requestMIDIAccess)
    throw Error(
      'Web MIDI unavailable. Use localhost or HTTPS in a Web MIDI browser. The on-screen keys also play the synth.',
    )
  const [access] = await Promise.all([navigator.requestMIDIAccess(), node ? null : start()])
  midi = access
  midi.onstatechange = detect
  detect()
})
for (let ch = 1; ch <= 16; ch++) $('channel').append(opt('Ch ' + ch, ch))
for (const id of ['channel', 'port'])
  on(
    id,
    () => {
      for (const n of connected) releasePort(n)
    },
    'change',
  )
const fingers = new Map()
function off(id) {
  const k = fingers.get(id)
  if (!k) return
  if (k.started == null) {
    // A quick tap can end before the audio processor has loaded.
    k.released = true
    return
  }
  fingers.delete(id)
  // Keep a short tap audible even when both edges reach the same audio block.
  const earliest = k.started + 30
  send(noteOff(k.key, k.port, k.ch), performance.now() < earliest ? earliest : undefined)
}
async function down(id, key) {
  if (!m || paused || fingers.has(id)) return
  const k = { key, port: +$('localPort').value || +$('port').value || 1, ch: +$('channel').value || 1 }
  fingers.set(id, k)
  if (!node) await start()
  if (!node || fingers.get(id) !== k) return
  k.started = performance.now()
  if (m.inputParts.length || m.parts.some((p) => p.group >= 0)) send(noteOn(key, 104, k.port, k.ch))
  else send(trigger(1))
  if (k.released) off(id)
}
for (let key = 48, white = 0; key <= 72; key++) {
  const sharp = [1, 3, 6, 8, 10].includes(key % 12)
  const b = el('button', key % 12 === 0 ? keyName(key) : '', sharp ? 'sharp' : '')
  b.dataset.key = key
  b.setAttribute('aria-label', keyName(key))
  if (sharp) b.style.left = (white / 15) * 100 - 2.1 + '%'
  else white++
  b.onpointerdown = wrap((e) => {
    e.preventDefault()
    b.setPointerCapture(e.pointerId)
    return down(e.pointerId, key)
  })
  b.onpointerup = (e) => {
    // Some mobile browsers grant audio activation only on touch release.
    if (ctx?.state === 'suspended') ctx.resume().catch((e) => msg(e.message))
    off(e.pointerId)
  }
  b.onlostpointercapture = (e) => off(e.pointerId)
  $('keys').append(b)
}
const keys = 'awsedftgyhujk'
window.addEventListener(
  'keydown',
  wrap((e) => {
    const idx = keys.indexOf(e.key.toLowerCase())
    if (
      idx < 0 ||
      e.ctrlKey ||
      e.metaKey ||
      e.altKey ||
      (e.target !== $('example') && ['INPUT', 'TEXTAREA', 'SELECT'].includes(e.target.tagName))
    )
      return
    // Keep arrow navigation in the patch menu, but don't let note keys trigger type-ahead.
    if (e.target === $('example')) e.preventDefault()
    if (!e.repeat) return down(e.code, 60 + idx)
  }),
)
window.addEventListener('keyup', (e) => off(e.code))
window.addEventListener('blur', () => {
  for (const id of fingers.keys()) off(id)
})
on('sustain', () =>
  send(cc(64, toggle('sustain') ? 127 : 0, +$('port').value || 1, +$('channel').value || 1)),
)
on('panic', () => {
  fingers.clear()
  $('sustain').ariaPressed = 'false'
  send(panic)
})
on('chord', async () => {
  if (!node) await start()
  for (const key of [48, 55, 60, 64, 67, 71]) {
    const id = ++eventSerial + '-chord'
    await down(id, key)
    setTimeout(() => off(id), 1100)
  }
})

const reg = (i) => ['X', 'Y', 'OUT'][i - 64] || 'R' + i
const buf = (b) =>
  b === 24 ? 'MIDI in' : b === 25 ? 'MIDI out' : b < 8 ? 'B' + b : b < 16 ? 'IN' + (b - 8) : 'OUT' + (b - 16)
const title = ([p, b, i]) =>
  (p < 0 ? '' : m.parts[p].label + ' · ') + (b < 0 ? reg(i) : buf(b) + '[' + i + ']')
const count = ([p, b]) =>
  b < 0 ? 67 : p < 0 ? (m.f.isStream(b) ? BLOCK : m.f.globalLength(b)) : m.f.partLength(p, b)
function pick(i) {
  follow = false
  selected = i
  partKey = ''
  if (cell[0] >= 0) cell = [i, -1, 0]
  renderInspection()
}
function setCell(loc) {
  cell = loc
  if (loc[0] >= 0) selected = loc[0]
  if (loc[1] >= 0) $('offset').value = Math.floor(loc[2] / 64) * 64
  partKey = ''
  renderInspection()
}
function rule(item) {
  const at = stops.findIndex((s) => equal(s, item))
  if (at >= 0) stops.splice(at, 1)
  else {
    if (stops.length >= 64) throw Error('64 stops already set')
    stops.push(item)
  }
  configure()
  partKey = ''
  renderInspection()
  if (node && $('mode').value === 'live')
    msg('Breakpoints are active during replay and Debug. Live playback continues.')
}
function renderInspection() {
  if (!m || !tape) return
  const p = m.parts[selected],
    pc = m.pc
  $('part').value = selected
  for (const a of $('path').querySelectorAll('[data-def]')) a.ariaPressed = String(+a.dataset.def === p.def)
  const key = selected + '-' + cell[0] + '-' + cell[1]
  if (key !== partKey) {
    partKey = key
    const list = $('listing')
    list.replaceChildren()
    const lines = p.listing.split('\n'),
      labels = []
    let cursor = 0
    for (const [i, op] of p.code.entries()) {
      while (cursor < lines.length) {
        const line = lines[cursor++]
        if (line.endsWith(':')) list.append(el('strong', line))
        if (line.startsWith('  ')) break
      }
      const stop = stops.find((s) => s[0] === selected && s[3] === i)
      const row = button('', () =>
        rule(stop || [selected, -1, +$('condReg').value, i, +$('cond').value, +$('condValue').value]),
      )
      row.append(
        el('b', stop ? '●' : ''),
        el('span', i),
        el('em', Array.from(op.bytes, (x) => hex(x)).join(' ')),
        el('code', op.op),
      )
      row.dataset.pc = i
      row.title = 'Line ' + op.line + ' · Break before instruction'
      list.append(row)
    }
    $('area').replaceChildren(
      opt('Registers', '-1'),
      ...m.buses.map((b) => opt('B' + b.id + (b.stream ? ' · streaming' : ' · shared'), 'g' + b.id)),
      ...p.buffers.filter((b) => !b.global).map((b) => opt(buf(b.id) + ' · ' + b.name, b.id)),
    )
    $('area').value = cell[0] < 0 ? 'g' + cell[1] : cell[1]
    $('rules').replaceChildren(
      ...stops.map((s) =>
        button(
          (s[4] >= 9
            ? musicNames[s[4]] + (s[4] === 10 ? s[2] + ' ≥ ' : ' ') + (s[4] === 11 ? '' : s[5])
            : s[4] >= 7
              ? (s[4] === 7 ? 'Write ' : 'Change ') + title(s)
              : m.parts[s[0]].label +
                ' · PC ' +
                s[3] +
                (s[4] ? ' if ' + reg(s[2]) + ['', '=', '≠', '<', '≤', '>', '≥'][s[4]] + s[5] : '')) + ' ×',
          () => rule(s),
        ),
      ),
    )
  }
  $('listing').querySelector('.here')?.classList.remove('here')
  const row = selected === m.part ? $('listing').querySelector('[data-pc="' + pc + '"]') : null
  if (row) {
    row.classList.add('here')
    const box = $('listing'),
      y = row.getBoundingClientRect().top - box.getBoundingClientRect().top
    if (y < 8 || y > box.clientHeight - 32) box.scrollTop += y - 85
  }
  $('pc').textContent =
    m.part < 0
      ? m.frame < BLOCK
        ? 'Between hooks · frame ' + m.frame
        : 'Block complete'
      : m.parts[m.part].label +
        ' · PC ' +
        pc +
        ' · ' +
        (m.parts[m.part].code[pc]?.op || 'fault') +
        ' · stack ' +
        m.f.partInfo(m.part, 7) +
        ' · ' +
        m.f.partInfo(m.part, 8) +
        ' work'
  const [part, b, idx] = cell
  const bank = $('banks')
  const top = bank.scrollTop
  bank.replaceChildren()
  const size = count(cell)
  const first = b < 0 ? 0 : Math.min(Math.max(0, +$('offset').value | 0), Math.max(0, size - 1))
  $('offset').value = first
  $('pager').hidden = b < 0
  $('size').textContent = size + ' cells'
  $('prev').disabled = !first
  $('next').disabled = first + 64 >= size
  for (let i = first; i < Math.min(size, first + (b < 0 ? 67 : 64)); i++) {
    const loc = [part, b, i],
      v = m.read(loc)
    const r = b < 0 ? p.regs.find((r) => r.id === i) : null
    const text =
      raw && b < 0
        ? '0x' +
          (profile === 'FLOAT64' ? hex(m.f.partRaw(selected, i, 1), 8) : '') +
          hex(m.f.partRaw(selected, i, 0), 8)
        : num(v)
    const a = button('', () => setCell(loc))
    const name = b < 0 ? reg(i) + (r ? ' · ' + r.name : '') : buf(b) + '[' + i + ']'
    a.append(el('span', name), text)
    a.title = name + ' = ' + v
    a.classList.toggle('selected', idx === i)
    const w = changes.find((w) => equal(w.loc, loc))
    if (w) {
      a.classList.add(w.before === w.after ? 'written' : 'changed')
      a.title = num(w.before) + ' → ' + num(w.after)
    }
    bank.append(a)
  }
  if (b < 0)
    for (let i = 0; i < 8; i++) {
      const j = m.f.partIndirect(selected, i)
      bank.append(el('samp', 'I' + i + ' → ' + (j === 255 ? '—' : j >= 128 ? reg(j - 128) : buf(j))))
    }
  bank.scrollTop = top
  $('target').textContent = b < 0 ? reg(idx) : buf(b) + '[' + idx + ']'
  $('value').value = m.read(cell)
  $('length').max = Math.max(1, Math.min(16, size - idx))
  $('follow').ariaPressed = String(follow)
}
for (let i = 0; i < 67; i++) $('condReg').append(opt(reg(i), i))
on('part', () => pick(+$('part').value), 'change')
on('follow', () => {
  follow = !follow
  render()
})
on(
  'area',
  () => {
    const v = $('area').value
    setCell(v.startsWith('g') ? [-1, +v.slice(1), 0] : [selected, +v, 0])
  },
  'change',
)
on('raw', () => {
  raw = toggle('raw')
  renderInspection()
})
on('prev', () => setCell([...cell.slice(0, 2), Math.max(0, +$('offset').value - 64)]))
on('next', () => setCell([...cell.slice(0, 2), +$('offset').value + 64]))
on('offset', renderInspection, 'change')
on('watch', () => rule([...cell, -1, 7, 0]))
on('change', () => rule([...cell, -1, 8, 0]))
on('edit', () => {
  if (!$('value').value) throw Error('Enter a value for the selected cell')
  tape.fork([...cell, +$('value').value, 0])
  render()
  msg(
    'Created history ' + String.fromCharCode(65 + tape.selected) + '. Run forward or compare the recordings.',
  )
})
on('writer', () => {
  review()
  const hit = tape.lastWriter(cell)
  follow = true
  render()
  msg(
    !hit
      ? 'No writer in the retained interval.'
      : hit.edit
        ? 'Edited at this position.'
        : hit.event >= 0
          ? 'Event · ' + describe(tape.eventsAt()[hit.event])
          : hit.part < 0
            ? 'Host write'
            : 'Writer · ' + m.parts[hit.part].label + ' · PC ' + hit.pc,
  )
})
function changeWatches(list) {
  if (list.length > 16) throw Error('At most 16 recorded cells')
  const bytes = tape.bytes + (list.length - watches.length) * tape.blocks.length * 16
  if (bytes + 128 * tape.branches.reduce((n, b) => n + b.edits.length, 0) > LIMIT)
    throw Error('Shorten the recording before adding more lanes')
  tape.bytes = bytes
  watches = list
  configure(true)
  // Rebuild any newly requested lanes from the retained input.
  const bi = tape.index,
    pos = m.steps,
    branch = tape.selected
  const view = offline
  const t = new Tape(view, tape.blocks, list)
  t.branch.edits = tape.branches[0].edits
  view.restore(t.blocks[0].state)
  for (let i = 0; i < t.blocks.length; i++) {
    t.open(i)
    t.drive(-1, -1, false, false, true)
    t.block.lanes = list.map((w) => view.read(w.cell))
  }
  tape.watches = list
  for (const b of tape.branches) {
    b.lanes.clear()
    b.audio.clear()
  }
  tape.trim()
  tape.selected = branch
  tape.seek(bi, pos)
  render()
}
on('record', () => {
  let next = watches.slice()
  for (let i = 0; i < Math.min(16, Math.max(1, +$('length').value)); i++) {
    const loc = [cell[0], cell[1], cell[2] + i]
    if (loc[2] >= count(cell)) break
    if (!next.some((w) => equal(w.cell, loc))) next.push({ cell: loc })
  }
  changeWatches(next)
})
function render() {
  if (!tape) return
  if (follow && m.part >= 0) {
    if (cell[0] !== -1 && cell[0] !== m.part) cell = [m.part, -1, 0]
    selected = m.part
  }
  $('review').hidden = !paused
  $('review').textContent = parked ? 'Return to live' : 'Review trace'
  for (const id of ['back', 'rewind', 'seek', 'branch', 'discard']) $(id).disabled = paused && !parked
  $('seek').max = tape.end
  $('seek').value = tape.cursor
  const status =
    tape.status === 4
      ? 'Fault · ' + m.string(m.f.partError(m.part))
      : tape.status === 3
        ? 'Watchpoint'
        : tape.status === 2
          ? 'Breakpoint'
          : tape.cursor === tape.end
            ? 'End of replay'
            : ''
  $('position').textContent =
    (status ? status + ' · ' : '') +
    'Block ' +
    (tape.index + 1) +
    '/' +
    tape.blocks.length +
    ' · Frame ' +
    tape.cursor +
    ' · Op ' +
    m.steps
  $('branch').replaceChildren(
    ...tape.branches.map((b, i) => opt(i ? 'Edit ' + String.fromCharCode(65 + i) : 'A · Original', i)),
  )
  $('branch').value = tape.selected
  $('discard').disabled = !tape.selected || (paused && !parked)
  $('compare').disabled = tape.branches.length < 2
  if (!node || paused) {
    $('capacity').textContent = (tape.used / 1048576).toFixed(2) + ' / 16 MiB'
    updateVoices(m.parts.map((p) => [m.f.partInfo(p.i, 4), m.f.partInfo(p.i, 5)]))
    controlsAtCursor()
    $('work').textContent = m.steps + ' ops · ' + m.rate + ' Hz'
  }
  $('eventLog').replaceChildren(
    ...tape.eventsAt().map((e, i) => {
      const label =
        typed() && [0, 1, 2, 7].includes(e[1])
          ? button(describe(e), () => editInput(i, e))
          : el('span', describe(e))
      if (i < m.f.rackPosition(3)) label.style.color = colors[1]
      return label
    }),
  )
  midiTrace()
  $('laneList').replaceChildren(
    ...watches.map((w, i) => {
      const btn = button(title(w.cell) + ' · ' + num(m.read(w.cell)) + ' ×', () =>
        changeWatches(watches.filter((a) => a !== w)),
      )
      btn.style.color = colors[(i + 1) % colors.length]
      return btn
    }),
  )
  renderInspection()
  plot()
  if (!node || paused) drawScope()
}
const plotStart = (width) => (width > 520 ? 145 : 83)
let noteMarkers = []
function plot() {
  const canvas = $('plot'),
    d = devicePixelRatio || 1
  const width = canvas.clientWidth
  if (!width) return
  const mic = typed() && tape.blocks.some((block) => block.input.length)
  const height = Math.max(122, 46 + 32 * watches.length + (mic ? 32 : 0) + (typed() ? 52 : 0))
  canvas.style.height = height + 'px'
  canvas.width = width * d
  canvas.height = height * d
  const g = canvas.getContext('2d')
  g.scale(d, d)
  let blocks = tape.blocks,
    b = tape.branch
  let cursor = tape.cursor / tape.end
  if (zoom) {
    if (!detail || detail.index !== tape.index || detail.branch !== b || detail.list !== tape.watches) {
      const view = offline
      view.restore(tape.startState)
      const zoomed = new Tape(
        view,
        [{ ...tape.block, events: tape.eventsAt(), state: tape.startState }],
        watches,
      )
      zoomed.branch.edits = tape.edits.map((e) => ({ ...e, i: 0 }))
      zoomed.open(0)
      const values = Array.from({ length: BLOCK }, (_, n) => {
        zoomed.drive(-1, n + 1)
        return watches.map((w) => view.read(w.cell))
      })
      const audio = view.audio()
      detail = {
        index: tape.index,
        branch: b,
        list: tape.watches,
        blocks: values.map((lanes, i) => ({ lanes, audio: audio.subarray(i, i + 1) })),
      }
    }
    blocks = detail.blocks
    b = beginBranch()
    cursor = m.frame / BLOCK
  }
  g.font = '11px monospace'
  g.lineWidth = 1.2
  const lane = (name, top, h, color, data, lo, hi) => {
    const start = plotStart(width)
    g.fillStyle = color
    g.fillText(name, 6, top + h / 2 + 3, start - 12)
    g.strokeStyle = '#293137'
    g.beginPath()
    g.moveTo(start, top + h)
    g.lineTo(width, top + h)
    g.stroke()
    g.strokeStyle = color
    g.beginPath()
    for (let i = 0; i < data.length; i++) {
      const x = start + ((width - start) * i) / data.length,
        y = (v) => top + 3 + (h - 6) * (1 - (v - lo) / (hi - lo || 1))
      const [min, max] = data[i]
      g.lineTo(x, y(min))
      g.lineTo(x, y(max))
    }
    g.stroke()
    g.fillRect(start + (width - start) * cursor, top, 1, h)
  }
  const wave = blocks.map((a, i) => {
    const samples = b.audio.get(i) || a.audio
    let low = 0,
      high = 0
    for (const v of samples) {
      if (v < low) low = v
      if (v > high) high = v
    }
    return [low, high]
  })
  const peak = Math.max(0.01, ...wave.map(([a, b]) => Math.max(-a, b)))
  lane(
    zoom ? '128 frames · L' : ((1000 * tape.end) / rate).toFixed(0) + ' ms · L',
    0,
    46,
    colors[0],
    wave,
    -peak,
    peak,
  )
  if (mic) {
    const input = blocks.map((a, i) => {
      const samples = zoom ? tape.block.input[0]?.subarray(i, i + 1) : a.input[0]
      return samples ? [Math.min(0, ...samples), Math.max(0, ...samples)] : [0, 0]
    })
    lane('Mic / input', 46, 32, colors[2], input, -1, 1)
  }
  watches.forEach((w, j) => {
    const data = blocks.map((a, i) => (b.lanes.get(i) || a.lanes)[j] ?? 0)
    lane(
      title(w.cell),
      (mic ? 78 : 46) + j * 32,
      32,
      colors[(j + 1) % colors.length],
      data.map((v) => [v, v]),
      Math.min(0, ...data),
      Math.max(0.0001, ...data),
    )
  })
  noteMarkers = []
  if (typed()) {
    const start = plotStart(width),
      top = height - 22
    g.fillStyle = colors[1]
    g.fillText('MIDI in', 6, top - 12)
    g.fillText('MIDI out', 6, top + 14)
    const begin = zoom ? tape.index : 0,
      end = zoom ? tape.index + 1 : tape.blocks.length
    const at = (i, offset) => start + ((width - start) * (i - begin + offset / BLOCK)) / (end - begin)
    for (let i = begin; i < end; i++) {
      for (const [offset, type] of tape.eventsAt(i)) {
        if (![0, 1, 2, 7].includes(type)) continue
        g.fillStyle = type === 0 ? colors[0] : type === 1 ? colors[2] : colors[1]
        g.fillRect(at(i, offset), top - 24, 2, 13)
      }
      for (const e of tape.messagesAt(i)) {
        const x = at(i, e.frame || 0),
          kind = e.data?.[0] >> 4
        const on = kind === 9 && e.data[2],
          off = kind === 8 || (kind === 9 && !on)
        g.fillStyle = e.dropped || !e.valid ? '#ff7373' : on ? colors[0] : off ? colors[2] : colors[1]
        if (kind === 11) {
          const h = 1 + (16 * e.data[2]) / 127
          g.fillRect(x, top + 18 - h, 1, h)
        } else {
          g.fillRect(x, top + (on ? 0 : off ? 9 : 5), 3, 8)
          if (on || off) noteMarkers.push({ x, y: top + (on ? 4 : 13), index: i, item: e })
        }
      }
    }
    g.fillStyle = colors[1]
    g.fillRect(start + (width - start) * cursor, top - 26, 1, 48)
  }
  syncPlayheads()
}
function move(fn) {
  changes = []
  msg()
  $('delta').textContent = 'Step once to see an instruction’s writes.'
  fn()
  render()
}
on('step', () =>
  move(() => {
    const f = m.f
    for (let j = 0; ; j++) {
      const p = f.affected(j, 0)
      if (p < -1) break
      const b = f.affected(j, 1),
        first = f.affected(j, 2),
        n = f.affected(j, 3)
      for (let k = 0; k < n; k++) {
        const loc = [p, b, first + k]
        changes.push({ loc, before: m.read(loc) })
      }
    }
    tape.run('op', 1)
    for (const w of changes) w.after = m.read(w.loc)
    const changed = changes.filter((w) => w.before !== w.after)
    $('delta').textContent = changes.length
      ? changed.length +
        ' changed / ' +
        changes.length +
        ' written\n' +
        changes
          .slice(0, 256)
          .map((w) => title(w.loc) + '   ' + num(w.before) + ' → ' + num(w.after))
          .join('\n')
      : 'No register or buffer writes.'
  }),
)
on('cycle', () => move(() => tape.run('cycle', 1)))
on('block', () => move(() => tape.run('block', 1)))
on('run', () => move(() => tape.run($('unit').value, Math.min(1e6, Math.max(1, +$('n').value | 0)))))
on('continue', () => move(() => tape.run('block', tape.blocks.length)))
on('back', () => move(() => tape.back()))
on('rewind', () => move(() => tape.seek(0, 0)))
on('branch', () => move(() => tape.select(+$('branch').value)), 'change')
on('discard', () =>
  move(() => {
    clearAuditions()
    tape.branches.splice(tape.selected, 1)
    tape.select(0)
  }),
)
function seek(x) {
  cancelAnimationFrame(pendingSeek)
  pendingSeek = requestAnimationFrame(wrap(() => move(() => tape.sample(x))))
}
on('zoom', () => {
  zoom = toggle('zoom')
  plot()
})
on('seek', () => seek(+$('seek').value), 'input')
on('plot', (e) => {
  const r = $('plot').getBoundingClientRect(),
    left = plotStart(r.width)
  const fraction = Math.max(0, Math.min(1, (e.clientX - r.left - left) / (r.width - left)))
  const x = e.clientX - r.left,
    y = e.clientY - r.top
  const hits = noteMarkers.filter((marker) => Math.abs(x - marker.x) <= 6 && Math.abs(y - marker.y) <= 6)
  if (hits.length) {
    hits.sort((a, b) => Math.hypot(x - a.x, y - a.y) - Math.hypot(x - b.x, y - b.y))
    return goToEmit(hits[0].item, hits[0].index)
  }
  if (paused && !parked) return
  seek(zoom ? tape.index * BLOCK + fraction * BLOCK : fraction * tape.end)
})
// Audition playback follows the media clock without seeking or rerendering the VM.
const playheads = new Map()
let playbackFrame
function syncPlayheads() {
  cancelAnimationFrame(playbackFrame)
  if (!playheads.size) return
  const width = $('plot').clientWidth
  const left = plotStart(width)
  let playing = false
  for (const [player, line] of playheads) {
    const frame = player.currentTime * rate
    const fraction = zoom ? frame / BLOCK - tape.index : frame / tape.end
    line.hidden = player.ended || (player.paused && !frame) || fraction < 0 || fraction > 1
    if (!line.hidden) line.style.transform = 'translateX(' + (left + fraction * (width - left)) + 'px)'
    if (!player.paused && !player.ended) playing = true
  }
  if (playing) playbackFrame = requestAnimationFrame(syncPlayheads)
}
function clearAuditions() {
  cancelAnimationFrame(playbackFrame)
  for (const [player, line] of playheads) {
    player.pause()
    URL.revokeObjectURL(player.src)
    line.remove()
  }
  playheads.clear()
  $('auditions').replaceChildren()
  $('auditions').hidden = true
}
function exportAudio(branch) {
  return tape.audio(offline, branch)
}
// Pulse has no audio port. Monitor its actual CC stream locally without
// changing the recorded channels, WAV export or external MIDI routing.
function monitorPulse(data, branch) {
  let target = 0, colour = 0
  const length = data[0].length
  for (let b = 0; b < tape.blocks.length; b++) {
    const messages = tape.messagesAt(b, tape.branches[branch])
    let m = 0
    for (let j = 0; j < BLOCK; j++) {
      while (m < messages.length && (messages[m].frame || 0) <= j) {
        const event = messages[m++]
        if (event.valid && event.data[0] >> 4 === 11 && event.data[1] === 74)
          target = event.data[2] / 127
      }
      colour += (target - colour) * 0.02
      const i = b * BLOCK + j, t = i * 2 * Math.PI / rate
      const fade = Math.min(1, i / 240, (length - 1 - i) / 960)
      let sum = 0
      for (const hz of [146.83, 220, 349.23])
        sum += Math.sin(t * hz + 2.8 * colour * Math.sin(t * hz * 2))
      data[0][i] = data[1][i] = fade * sum * 0.13
    }
  }
}
function auditions(pair) {
  clearAuditions()
  const box = $('auditions')
  box.hidden = false
  let a
  for (const i of pair ? [0, tape.selected || 1] : [tape.selected]) {
    const data = exportAudio(i)
    if ($('example').value === 'pulse') monitorPulse(data, i)
    const player = labSound.media(el('audio'))
    player.controls = true
    player.src = URL.createObjectURL(wav(data, rate))
    const label = String.fromCharCode(65 + i)
    player.setAttribute('aria-label', 'Play history ' + label)
    const line = el('span', null, 'playhead')
    line.hidden = true
    line.setAttribute('aria-hidden', 'true')
    if (pair) line.dataset.label = label
    $('tracePlot').append(line)
    playheads.set(player, line)
    for (const event of ['play', 'pause', 'seeking', 'seeked', 'ended'])
      player.addEventListener(event, syncPlayheads)
    box.append(el('strong', label + ' '), player)
    if (a) {
      let peak = 0
      for (let c = 0; c < 2; c++)
        for (let j = 0; j < a[c].length; j++) peak = Math.max(peak, Math.abs(a[c][j] - data[c][j]))
      box.append(el('samp', ' Peak difference ' + num(peak)))
    }
    a = data
  }
  if (!pair)
    box
      .querySelector('audio')
      .play()
      .catch(() => {})
}
on('listen', () => auditions(false))
on('audition', () => auditions(false))
const updateAudition = () => { $('audition').disabled = !labSound.enabled }
on('soundToggle', updateAudition, 'soundchange')
updateAudition()
on('compare', () => auditions(true))
on('patches', () => {
  $('library').hidden = !$('library').hidden
})
on('compose', () => {
  $('editor').hidden = !$('editor').hidden
})
on(
  'code',
  () => {
    dirty = true
    $('draft').textContent = 'Unapplied draft'
  },
  'input',
)
on('compile', async () => {
  const text = $('code').value
  await install([text.includes('@part ') ? text : '@part Solo - mix\n' + text], profile, false)
  msg('Applied at the next block boundary.')
})
on(
  'code',
  (e) => {
    if (e.key === 'Enter' && (e.ctrlKey || e.metaKey)) {
      $('compile').click()
      e.preventDefault()
    }
  },
  'keydown',
)
on('example', example, 'change')
on(
  'profile',
  async () => {
    try {
      await install([src], $('profile').value)
    } finally {
      $('profile').value = profile
    }
  },
  'change',
)
function catalog() {
  const root = $('catalog')
  root.replaceChildren(
    ...library.map((a, i) => {
      const row = el('div', null, 'row')
      const box = el('input')
      box.type = 'checkbox'
      box.checked = a.checked
      box.onchange = () => (a.checked = box.checked)
      const label = el('label')
      label.append(box, a.name)
      row.append(
        label,
        el('samp', typeof a.data === 'string' ? 'Source' : 'Compiled'),
        el('span', '', 'spacer'),
        button('↑', () => {
          if (i) {
            library.splice(i, 1)
            library.splice(i - 1, 0, a)
            catalog()
          }
        }),
        button('Remove', () => {
          library.splice(i, 1)
          catalog()
        }),
      )
      return row
    }),
  )
}
on('add', () => {
  library.push({
    name: 'Selection ' + (library.length + 1) + ' · ' + m.parts[0].name,
    data: m.image,
    checked: false,
  })
  catalog()
})
on('activate', () => install(library.filter((a) => a.checked).map((a) => a.data)))
function bytes(data) {
  let s = ''
  for (let i = 0; i < data.length; i += 0x4000) s += String.fromCharCode(...data.subarray(i, i + 0x4000))
  return btoa(s)
}
const decode = (s) => Uint8Array.from(atob(s), (c) => c.charCodeAt(0))
const pack = (x) => bytes(new Uint8Array(x.buffer, x.byteOffset, x.byteLength))
const unpack = (x) => new Float32Array(decode(x).buffer)
function session() {
  return JSON.stringify({
    format: 'studio-1',
    profile,
    rate,
    src,
    draft: $('code').value,
    stops,
    watches,
    initial,
    index: tape.index,
    steps: m.steps,
    idleFrame: m.part < 0 ? m.frame : -1,
    inspection: { selected, cell, follow, zoom },
    selected: tape.selected,
    branches: tape.branches.map((b) => b.edits),
    blocks: tape.blocks.map((b) => ({
      state: b.state ? bytes(b.state) : null,
      input: b.input.map(pack),
      events: b.events,
      audio: pack(b.audio),
      lanes: b.lanes,
    })),
  })
}
async function restoreSession(data) {
  if (
    data.format !== 'studio-1' ||
    data.rate !== rate ||
    !Array.isArray(data.blocks) ||
    data.blocks.length > 12000 ||
    !data.branches.length ||
    data.branches.length > 4 ||
    data.watches.length > 16 ||
    data.stops.length > 64
  )
    throw Error('Unsupported or oversized session')
  const blocks = data.blocks.map((b) => {
    const input = b.input.map(unpack),
      audio = unpack(b.audio)
    if (
      input.length > 2 ||
      [...input, audio].some((x) => x.length !== BLOCK || !x.every(Number.isFinite)) ||
      b.events.length > 128 ||
      b.events.some((e) => e.length !== 7 || !e.every(Number.isFinite)) ||
      b.lanes.length > 16
    )
      throw Error('Invalid capture')
    return { ...b, input, audio, state: b.state ? decode(b.state) : null }
  })
  const check = new Machine(await moduleFor(data.profile), rate, [data.src])
  const temp = new Tape(check, blocks, data.watches)
  const tuple = (a, n) => Array.isArray(a) && a.length === n && a.every(Number.isFinite)
  const validCell = ([part, b, i]) =>
    [part, b, i].every(Number.isInteger) &&
    part >= -1 &&
    part < check.count &&
    i >= 0 &&
    (b === -1
      ? part >= 0 && i < 67
      : b >= 0 &&
        (part < 0
          ? b < 8 && i < check.f.globalLength(b)
          : b < 24
            ? i < check.f.partLength(part, b)
            : (b === 24 || b === 25) && i < 4 * check.f.midiInfo(part, b - 24, -1, 2)))
  check.start([], [])
  if (
    !Array.isArray(data.initial) ||
    data.initial.length > 112 ||
    data.initial.some((e) => !tuple(e, 7) || ![2, 4].includes(e[1])) ||
    !Number.isInteger(data.index) ||
    !blocks[data.index] ||
    !Number.isInteger(data.steps) ||
    data.steps < 0 ||
    data.stops.some(
      (s) =>
        !tuple(s, 6) ||
        (s[4] < 9 && !validCell(s)) ||
        !Number.isInteger(s[4]) ||
        s[4] < 0 ||
        s[4] > 13 ||
        (s[4] < 7 && s[0] < 0),
    )
  )
    throw Error('Invalid controls, cursor or breakpoint')
  for (const b of blocks) {
    if (b.state) check.restore(b.state)
    check.start(b.input, b.events)
    check.f.rackDrive(-1, -1, 0, 0, 1)
    b.midi = check.messages()
  }
  for (const w of data.watches) if (!tuple(w.cell, 3) || !validCell(w.cell)) throw Error('Invalid lane')
  if (
    !Number.isInteger(data.selected) ||
    !data.branches[data.selected] ||
    data.branches.some(
      (b) =>
        !Array.isArray(b) ||
        b.length > 4096 ||
        b.some(
          (e) =>
            !Number.isInteger(e.i) ||
            !blocks[e.i] ||
            !Number.isInteger(e.step) ||
            e.step < 0 ||
            (e.event != null
              ? !Number.isInteger(e.event) ||
                !blocks[e.i].events[e.event] ||
                !tuple(e.data, 7) ||
                ![0, 1, 2, 7].includes(e.data[1])
              : !tuple(e.args, 5) || !validCell(e.args)),
        ),
    )
  )
    throw Error('Invalid branch')
  temp.branches = data.branches.map((edits) => ({ ...beginBranch(), edits }))
  if (temp.used > LIMIT) throw Error('History memory full')
  temp.selected = data.selected
  const idle = data.idleFrame ?? -1
  const inspect = data.inspection
  if (
    !Number.isInteger(idle) ||
    idle < -1 ||
    idle > BLOCK ||
    (inspect &&
      (!Number.isInteger(inspect.selected) ||
        !check.parts[inspect.selected] ||
        !tuple(inspect.cell, 3) ||
        !validCell(inspect.cell) ||
        (inspect.cell[0] >= 0 && inspect.cell[0] !== inspect.selected)))
  )
    throw Error('Invalid inspection point')
  const step = idle < 0 ? data.steps : -1
  temp.seek(data.index, step, idle)
  await install([data.src], data.profile)
  initial = data.initial
  $('code').value = data.draft
  dirty = data.draft !== src
  $('draft').textContent = dirty ? 'Unapplied draft' : ''
  watches = data.watches
  stops = data.stops
  configure(true)
  tape = new Tape(m, blocks, watches)
  tape.branches = data.branches.map((edits) => ({ ...beginBranch(), edits }))
  tape.selected = data.selected
  tape.seek(data.index, step, idle)
  if (inspect) {
    selected = inspect.selected
    cell = inspect.cell
    follow = !!inspect.follow
    zoom = !!inspect.zoom
    $('zoom').ariaPressed = String(zoom)
    $('offset').value = Math.floor(cell[2] / 64) * 64
  }
  partKey = ''
  render()
  msg('Restored the captured input, events and histories.')
}
on(
  'save',
  () => {
    const kind = $('save').value
    $('save').value = ''
    if (!kind) return
    const data =
      kind === 'dvr'
        ? m.image
        : kind === 'rack'
          ? $('code').value
          : kind === 'dsp'
            ? m.parts[selected].listing
            : kind === 'wav'
              ? wav(exportAudio(tape.selected), rate)
              : session()
    download('miniMIDI.' + kind, new Blob([data]))
  },
  'change',
)
on('open', () => $('file').click())
on(
  'file',
  async () => {
    const files = Array.from($('file').files)
    $('file').value = ''
    if (!files.length) return
    const added = []
    for (const f of files) {
      if (f.size > 32 * 1024 * 1024) throw Error('File too large')
      if (f.name.endsWith('.json')) return restoreSession(JSON.parse(await f.text()))
      let data
      if (f.name.endsWith('.dvr')) data = new Uint8Array(await f.arrayBuffer())
      else {
        const text = f.name.endsWith('.dvm')
          ? new (await import('./engine.js')).Engine(mod)
              .build(new Uint8Array(await f.arrayBuffer()), rate)
              .metadata().listing
          : await f.text()
        data = text.includes('@part ') ? text : '@part Solo - mix\n' + text
      }
      added.push({ data, name: f.name, checked: true })
    }
    await install(added.map((p) => p.data))
    library.forEach((a) => (a.checked = false))
    library.push(...added)
    catalog()
  },
  'change',
)
window.addEventListener('resize', () => {
  if (tape) {
    plot()
    drawScope()
  }
})
on('retry', () => location.reload())
try {
  library = await Promise.all(
    [
      'ensemble',
      'modulator',
      'carrier',
      'track',
      'keys',
      'prism',
      'harmony',
      'vocal',
      'pulse',
      'split',
      'highest',
      'clock',
      'strum',
    ].map(async (name) => ({
      name,
      data: await load(name + '.rack'),
      checked: name === 'ensemble',
    })),
  )
  catalog()
  const patch = new URLSearchParams(location.search).get('patch')
  if (
    [
      'pluck',
      'pair',
      'ensemble',
      'track',
      'duet',
      'fault',
      'duo',
      'prism',
      'harmony',
      'vocal',
      'pulse',
      'split',
      'highest',
      'clock',
      'strum',
    ].includes(patch)
  )
    $('example').value = patch
  await example()
  document.querySelector('main').inert = false
  for (const id of ['profile', 'open', 'save']) $(id).disabled = false
} catch (error) {
  m = null
  tape = null
  state('Load failed')
  $('retry').hidden = false
  msg(error.message)
  console.error(error)
}
