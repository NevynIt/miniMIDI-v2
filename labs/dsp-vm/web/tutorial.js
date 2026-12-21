import { declarationId } from './language.js'
import { Engine, moduleFor } from './engine.js'
import { Machine, keyName, BLOCK, noteOn, noteOff } from './machine.js'
import { hex, codeOffset } from './bytes.js'
import { wav } from './audio.js'
import { tone, rate, phrase, playPhrase } from './guide-audio.js'

const $ = (id) => document.getElementById(id)
const node = (tag, text, cls) => {
  const n = document.createElement(tag)
  n.textContent = text
  if (cls) n.className = cls
  return n
}
const compact = (n) => String(+n.toFixed(5))
const button = (text, action) => {
  const b = node('button', text)
  b.onclick = action
  return b
}
async function sourceFile(name) {
  const res = await fetch(new URL('./examples/' + name, import.meta.url))
  if (!res.ok) throw Error('Missing ' + name)
  return res.text()
}
let stopAudio = () => {}
export function listen(id, text, samples) {
  const b = $(id)
  b.disabled = false
  b.onclick = () => {
    const playing = b.dataset.playing
    stopAudio()
    if (playing) return
    const url = URL.createObjectURL(wav([samples()], rate))
    const player = labSound.media(new Audio(url))
    b.textContent = '■ Stop'
    b.dataset.playing = 'true'
    const stop = () => {
      player.pause()
      URL.revokeObjectURL(url)
      delete b.dataset.playing
      b.textContent = '▶ ' + text
      stopAudio = () => {}
    }
    player.onended = stopAudio = stop
    player.play().catch((e) => {
      if (stopAudio !== stop) return
      stop()
      report(b.closest('section'), e)
    })
  }
}
window.addEventListener('hashchange', () => stopAudio())
function report(section, error) {
  const p = section.querySelector('.guideError')
  p.hidden = false
  p.textContent = 'Example unavailable. ' + error.message
}

// Explanations live next to their source lines. PC and bytes come from the compiler.
function annotate(name, source, code) {
  const card = $(name + 'Source'),
    note = $(name + 'Note')
  const rows = card.querySelector('.sourceRows'),
    tabs = card.querySelector('.sourceTabs')
  const lines = source.trimEnd().split('\n')
  const first = lines.findIndex((s) => s.startsWith('@part ')) + 1
  const descriptions = {
    '@instrument': 'Keys accepts MIDI channel 1 on any input port. Two voices share B3 starting at cell 0.',
    '@part': 'Bind Sine to Keys. Each voice gets its own VM and the mixer sums the outputs.',
  }
  const groups = new Map()
  let group = 'Wiring'
  const entries = []
  lines.forEach((raw, i) => {
    const [line, help] = raw.split(';')
    const text = line.trimEnd()
    if (!text) return
    const word = text.trim().split(/\s/)[0]
    if (word === '.index' && tabs) group = 'Registers'
    if (word.endsWith(':') && tabs && word !== 'sleep:') group = word.slice(0, -1)
    const pc = code.findIndex((op) => op.line === i + 1 - first)
    const index = entries.length
    if (!groups.has(group)) groups.set(group, index)
    const row = button('', () => select(index, true))
    const kind = word.startsWith('@')
      ? 'Manifest'
      : word.startsWith('.')
        ? 'Declaration'
        : word.endsWith(':')
          ? 'Label'
          : 'Instruction'
    row.dataset.kind = kind
    row.append(node('small', i + 1), node('code', text))
    entries.push({ row, text, kind, word, pc, group, help: help?.trim() || descriptions[word] })
  })
  function select(index, reveal = false) {
    const current = entries[index],
      { pc, kind, word, help, text } = current
    for (const entry of entries) {
      entry.row.hidden = entry.group !== current.group
      entry.row.setAttribute('aria-pressed', String(entry === current))
    }
    if (tabs)
      for (const b of tabs.children) b.setAttribute('aria-pressed', String(b.textContent === current.group))
    const prev = button('←', () => select(index - 1, true)),
      next = button('→', () => select(index + 1, true))
    prev.disabled = !index
    next.disabled = index === entries.length - 1
    prev.setAttribute('aria-label', 'Previous source line')
    next.setAttribute('aria-label', 'Next source line')
    const rail = node('div', '', 'rail')
    rail.append(node('span', kind + (pc >= 0 ? ' · PC ' + pc : ''), 'number'), prev, next)
    note.replaceChildren(rail, node('code', text.trim()), node('p', help))
    if (kind === 'Declaration' || kind === 'Manifest') {
      const a = node('a', word + ' fields →')
      a.href = '#' + declarationId(word)
      note.append(a)
    }
    if (pc >= 0) {
      const op = code[pc],
        a = node('a', word.toUpperCase() + ' →')
      a.href = '#op-' + word
      const encoded = node('div', '', 'encoding')
      encoded.append(node('samp', Array.from(op.bytes, (x) => hex(x)).join(' ')), node('code', op.op), a)
      note.append(encoded)
    }
    if (reveal && matchMedia('(max-width:920px)').matches) note.scrollIntoView({ block: 'nearest' })
  }
  if (tabs) tabs.replaceChildren(...Array.from(groups, ([title, i]) => button(title, () => select(i))))
  rows.replaceChildren(...entries.map((e) => e.row))
  select(tabs ? 0 : entries.findIndex((e) => e.word === 'tune'))
  const copy = card.querySelector('.copySource')
  copy.disabled = false
  copy.textContent = 'Copy all'
  copy.onclick = async () => {
    try {
      await navigator.clipboard.writeText(source)
      copy.textContent = 'Copied'
    } catch {
      const field = document.createElement('textarea')
      field.value = source
      field.readOnly = true
      field.setAttribute('aria-label', 'Full source to copy')
      card.querySelector('textarea')?.remove()
      card.append(field)
      field.select()
    }
  }
}

function path(samples, map) {
  return samples
    .map((x, i) => (i ? 'L' : 'M') + ((480 * i) / (samples.length - 1)).toFixed(1) + ' ' + map(x).toFixed(1))
    .join('')
}
async function oscillator() {
  const [module, source] = await Promise.all([moduleFor('FLOAT32'), sourceFile('tone.dsp')])
  const engine = new Engine(module).build(source, rate)
  const initial = engine.snapshot()
  const { code } = engine.metadata()
  const offset = codeOffset(engine.binary, code.length)
  code.forEach((op, i) => (op.bytes = engine.binary.slice(offset + 4 * i, offset + 4 * i + 4)))
  annotate('tone', source, code)
  const input = $('pitchCC')
  let position = null
  function update(value) {
    stopAudio()
    engine.restore(initial)
    position = value
    const { audio, hz, step, fraction } = tone(engine, value)
    $('ccReadout').textContent = value ?? '≈64'
    $('pitchHz').textContent = +hz.toFixed(2) + ' Hz'
    $('pitchPath').textContent = 'R12 = ' + compact(fraction) + '  →  R1 = ' + step + ' per frame'
    $('tonePlot')
      .querySelector('path')
      .setAttribute(
        'd',
        path(Array.from(audio), (x) => 48 - x * 185),
      )
  }
  input.disabled = false
  input.oninput = () => update(+input.value)
  $('pitchReset').onclick = () => {
    input.value = 64
    update(null)
  }
  update(null)
  listen('hearTone', 'Listen', () => {
    engine.restore(initial)
    const { audio } = tone(engine, position, 240)
    // Taper only the audition edges, leaving the plotted samples untouched.
    for (let i = 0; i < 240; i++) {
      audio[i] *= i / 240
      audio[audio.length - i - 1] *= i / 240
    }
    return audio
  })
}

const stages = ['Idle', 'Attack', 'Decay', 'Sustain', 'Release']
function voiceCard(v, index, curve, position) {
  const card = node('div', '', 'voiceCard')
  const rail = node('div', '', 'rail')
  rail.append(
    node('span', 'Voice ' + (index + 1)),
    node('strong', v.key),
    node('span', stages[v.stage] + ' · R4 ' + v.level.toFixed(3)),
  )
  const cells = node('div', '', 'cells')
  v.cells.forEach((value, i) => {
    const cell = node('div', '')
    const label = ['Note', 'Velocity', 'Gate'][i]
    cell.append(
      node('small', 'B3[' + (v.base + i) + ']'),
      node('strong', compact(value)),
      node('span', label + (i === 2 ? '' : ' ' + Math.round(value * 127))),
    )
    cells.append(cell)
  })
  const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg')
  svg.setAttribute('viewBox', '0 0 480 64')
  svg.setAttribute('preserveAspectRatio', 'none')
  svg.setAttribute('aria-hidden', 'true')
  const line = document.createElementNS(svg.namespaceURI, 'path')
  line.setAttribute(
    'd',
    path(curve, (x) => 60 - 56 * x),
  )
  const marker = document.createElementNS(svg.namespaceURI, 'path')
  marker.setAttribute('d', 'M' + Math.min(479, position * 480) + ' 0v64')
  svg.append(line, marker)
  card.append(rail, cells, svg)
  return card
}

async function instrument() {
  const [module, source] = await Promise.all([moduleFor('FLOAT32'), sourceFile('duo.rack')])
  const policy = $('policy'),
    takes = new Map()
  let current = 2
  function choose() {
    stopAudio()
    const drop = policy.value === 'drop'
    const text = drop ? source.replace(' oldest ', ' drop ') : source
    if (!takes.has(text)) {
      const vm = new Machine(module, rate, [text])
      takes.set(text, { ...playPhrase(vm), code: vm.parts[0].code })
    }
    const take = takes.get(text)
    $('openDuo').href = 'studio.html?patch=duo' + (drop ? '&policy=drop' : '')
    $('policyToken').textContent = policy.value
    annotate('duo', text, take.code)
    const decisions = [
      'C4 takes the first free voice. Its key is stored as 60 ÷ 127 in B3[0].',
      'E4 takes voice 2. The same SLOT instruction now returns 3. Both notes sound.',
      drop
        ? 'Both voices are held. G4 is dropped and the original pair keeps playing.'
        : 'Both voices are held. G4 replaces C4, the oldest note. Watch B3[0] and the new attack.',
      drop
        ? 'C4 is released. Its gate falls to zero while R4 fades.'
        : 'The late C4 release belongs to the old note. G4 keeps its gate.',
      'E4 releases. B3[5] is zero before the envelope reaches silence.',
      drop
        ? 'G4 never received a voice. Both envelopes have finished.'
        : 'G4 releases. Once both envelopes reach zero, DONE lets the voices sleep.',
    ]
    const events = $('events')
    const select = (i) => {
      current = i
      const { voices, position, ms } = take.snapshots[i]
      Array.from(events.children).forEach((b, j) => b.setAttribute('aria-pressed', String(i === j)))
      $('voiceGrid').replaceChildren(...voices.map((v, j) => voiceCard(v, j, take.curves[j], position)))
      $('decision').textContent = ms + ' ms · ' + decisions[i]
    }
    events.replaceChildren(
      ...phrase.map((e, i) =>
        button(i + 1 + ' · ' + keyName(e[4]) + (e[1] ? ' off' : ' on'), () => select(i)),
      ),
    )
    select(current)
    listen('hearDuo', 'Listen', () => take.audio)
  }
  policy.disabled = false
  policy.onchange = choose
  choose()
}
async function prism() {
  const [module, patch] = await Promise.all([moduleFor('FIXED16'), sourceFile('prism.rack')])
  const routes = { 5: [[2, 1], [4, 3], [6, 5]], 1: [[2, 1], [6, 5, 4, 3]], 32: [[1], [2], [3], [4], [5], [6]] }
  const clips = new Map()
  const buttons = Array.from(document.querySelectorAll('[data-fm]'))
  function select(id) {
    stopAudio()
    buttons.forEach((b) => b.setAttribute('aria-pressed', String(b.dataset.fm === id)))
    $('fmCall').textContent = 'native fm' + id + ', x, bell'
    $('openPrism').href = 'studio.html?patch=prism&fm=' + id
    $('fmPaths').replaceChildren(...routes[id].map((path) => {
      const row = node('div', '')
      for (const n of path) {
        if (row.children.length) row.append('→')
        row.append(node('b', n))
      }
      return row
    }))
    listen('hearFM', 'Listen', () => {
      if (!clips.has(id)) {
        const m = new Machine(module, rate, [patch.replace('native fm5,', 'native fm' + id + ',')], false)
        const audio = new Float32Array(540 * BLOCK)
        const events = { 0: noteOn(48), 76: noteOn(67, 83), 345: noteOff(67), 430: noteOff(48) }
        for (let i = 0; i < audio.length / BLOCK; i++) {
          m.start([], events[i] ? [events[i]] : [])
          if (m.f.rackDrive(-1, -1, 0, 0, 0) !== 0) throw Error('Prism failed at block ' + i)
          audio.set(m.audio(), i * BLOCK)
        }
        clips.set(id, audio)
      }
      return clips.get(id)
    })
  }
  buttons.forEach((b) => (b.onclick = () => select(b.dataset.fm)))
  select('5')
}
const tutorials = { assembly: oscillator, instruments: () => Promise.all([instrument(), prism()]) }
const started = new Map()
export function learn(id) {
  if (!tutorials[id]) return
  if (!started.has(id))
    started.set(
      id,
      tutorials[id]().catch((error) => report($(id), error)),
    )
  return started.get(id)
}
