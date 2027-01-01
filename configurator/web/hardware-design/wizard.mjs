import { attachSample } from './samples.mjs'
import { Resident, sendRack } from './stage-standard.mjs'
import { hardwareCheck } from './check.mjs'
import { mappingEditor } from './stage-midi.mjs'
import { estimate, limits } from './build-cost.mjs'
import { boardLiveTarget, labels, items, kit, coverage, missing, modules } from './match.mjs'
import { readSelection, boardSuffix } from './board-options.mjs'
import { boards, makeBench } from './bench.mjs'
import { makeDesign, problem } from './design.mjs'
import { readDesign } from '../files.mjs'
import { firmwareInput } from '../model/hardware.mjs'
import { sendDesign, standard } from './transfer.mjs'
import { prepareStage, preparePlayer, createStage } from './stage.mjs'

let live
const $ = (id) => document.getElementById(id)
const showCheck = hardwareCheck()
let resident
if (location.hash === '#loader') $('loader').open = true
const loaderBoard = $('loaderBoard')
loaderBoard.onchange = () => {
  $('loaderFile').href = loaderBoard.value + '-loader.uf2'
  $('loaderInfo').textContent =
    loaderBoard.value === 'rp2040-pizero'
      ? 'J1 for the computer. J2 for MIDI instruments or a hub. Check the SD and MIDI devices in Board.'
      : 'Connect to the computer over native USB. Use Board Live and USB audio. This profile leaves GPIO unused.'
}
loaderBoard.onchange()
$('restartLoader').onclick = async () => {
  const text = $('loaderStatus')
  try {
    const link = new Resident(await navigator.serial.requestPort())
    const who = await link.open()
    try {
      if (who.profile ? who.profile !== loaderBoard.value : who.target !== 'rp2040' || who.live)
        throw Error('Choose a matching resident board or an idle RP2040 MM2 receiver.')
      if (!confirm('Restart the connected RP2040 in BOOTSEL? Unsaved RAM changes will be lost.'))
        return
      await link.ok('bootsel')
      text.textContent = 'Copy the downloaded loader UF2 to RPI-RP2.'
    } finally {
      await link.close().catch(() => {})
    }
  } catch (e) {
    text.textContent = e.message
  }
}
$('restartLoader').hidden = !navigator.serial
$('sendRack').onclick = async () => {
  const image = resident
  if (!image) return
  $('sendRack').disabled = true
  try {
    const port = await navigator.serial.requestPort()
    if (image !== resident) return
    const status = (s) => {
      if (image === resident) $('built').textContent = s
    }
    const ok = await sendRack(port, image.profile, image.record, (n, total) =>
      status('Loading rack · ' + Math.floor((100 * n) / total) + '%'),
    )
    if (ok)
      status(
        'Rack loaded in RAM. Connect Board Live to play. Power cycling restores the startup rack.',
      )
  } catch (e) {
    if (image === resident) $('built').textContent = e.message
  } finally {
    $('sendRack').disabled = false
  }
}
function element(tag, text, css) {
  const el = document.createElement(tag)
  if (text) el.textContent = text
  if (css) el.className = css
  return el
}
function button(text, fn, selected) {
  const b = element('button', text)
  b.onclick = fn
  if (selected !== undefined) b.setAttribute('aria-pressed', String(selected))
  return b
}
const info = (text, css) => element('p', text, css)
const names = (rows) =>
  rows.map((r) => (r.qty === 1 ? '' : r.qty + ' × ') + items.get(r.code).name).join(' + ')
const usd = (cents) => '$' + (cents / 100).toFixed(2)
function price(rows) {
  if (isRecipe(rows)) return usd(quote.total) + ' parts subtotal'
  const { total, unpriced } = coverage(rows)
  return unpriced ? (total ? usd(total) + ' + unpriced parts' : 'Price pending') : usd(total)
}
function download(file, name) {
  const link = element('a')
  link.href = URL.createObjectURL(file)
  link.download = 'miniMIDI-' + name
  link.click()
  setTimeout(() => URL.revokeObjectURL(link.href), 30000)
}
function warn(text = '') {
  $('alert').textContent = text
  if (text) $('alert').scrollIntoView({ block: 'nearest' })
}
function missed() {
  warn('Allow a new tab or download the YAML and open it in the designer.')
}
const sections = ['goals', 'hardware', 'music', 'test']
const steps = ['Goals', 'Board', 'Music', 'Try & build']
const purposes = {
  synth: ['Play a synth', 'Choose instruments and layer their sounds.'],
  seq: ['Make a sequence', 'Record notes and repeat them in time.'],
  bridge: ['Bridge MIDI', 'Route notes between instruments or computers.'],
  monitor: ['Process MIDI', 'Filter notes or add an arpeggiator.'],
}
const params = new URLSearchParams(location.search)
const { build: recipe, invalid } = readSelection(params.get('bench'), params)
if (invalid) location.replace('bench.html?build=' + recipe.number + '&board=unsupported#detail')
const quote = recipe && estimate(recipe)
const sideHeaders = recipe?.board === 'zero' && params.get('pins') === 'sides'
const base = params.get('base') === 'perfboard' ? 'perfboard' : 'breadboard'
if (recipe)
  items.set(recipe.code, {
    ...recipe,
    name: recipe.number + ' · ' + recipe.name + ' · ' + boards[recipe.board],
    price: quote.total / 100,
    parts: quote.lines,
    url:
      'bench.html?build=' +
      recipe.number +
      '&base=' +
      base +
      boardSuffix(recipe, sideHeaders) +
      '#detail',
    note: recipe.trial,
  })
const isRecipe = (rs) => recipe && rs.length === 1 && rs[0].code === recipe.code
const requested =
  recipe?.goals ?? (params.get('goals') || '').split(',').filter((k) => Object.hasOwn(labels, k))
const goals = new Set(requested)
if (recipe)
  for (const key of (params.get('goals') || '').split(','))
    if (Object.hasOwn(purposes, key)) goals.add(key)
const initial = recipe
  ? [kit(recipe.code)]
  : (params.get('items') || '').split(',').map((s) => {
      const [code, n] = s.split('-')
      return { code, qty: Number(n) }
    })
let imported = !problem(initial) ? initial : null
if (!Object.keys(purposes).some((k) => goals.has(k))) {
  const fallback = imported && !coverage(imported).features.has('synth') ? 'seq' : 'synth'
  goals.add(goals.has('duo') ? 'bridge' : fallback)
}
let mount =
  imported && ['Perfboard', 'Custom carrier PCB'].includes(params.get('mount'))
    ? params.get('mount')
    : 'Separate boards'
const music = {
  registers: Math.max(1, Math.min(4, parseInt(params.get('registers'), 10) || 2)),
  surfaces: [],
  sounds: ['sound.piano'],
  effects: [],
  midi: goals.has('monitor') ? ['filter'] : [],
  tempo: 120,
  overdub: false,
  ...structuredClone(recipe?.music),
}
const requestedTempo = Number(params.get('tempo'))
if (Number.isInteger(requestedTempo) && requestedTempo >= 30 && requestedTempo <= 300)
  music.tempo = requestedTempo
let step = 0,
  unlocked = 0,
  rows = [],
  hardware,
  plan,
  planId,
  stopEditor,
  edited = false,
  version = 0
let catalogue,
  audio,
  source,
  preview,
  image,
  running = false,
  preparing = false
const frame = element('iframe')
frame.hidden = true
frame.title = 'Firmware Designer compiler'
frame.src = new URL('designer/wizard-engine.html', standard)
let serial = 0
const calls = new Map()
window.addEventListener('message', (e) => {
  if (
    e.source !== frame.contentWindow ||
    e.origin !== standard.origin ||
    e.data?.kind !== 'wizard-result'
  )
    return
  const { id, result, error } = e.data
  if (id === 0) {
    catalogue = result
    // Add named catalogue surfaces to a shared build link. This only edits
    // the plan. Permission and local port selection stay with the visitor.
    if (recipe)
      for (const key of (params.get('surfaces') || '').split(',')) {
        if (!music.surfaces.includes(key) && catalogue.surfaces.some((t) => t.key === key))
          music.surfaces.push(key)
      }
    if (recipe) {
      for (const field of ['sounds', 'effects', 'midi']) {
        const keys = [...new Set((params.get(field) || '').split(','))].filter((k) =>
          catalogue[field].some((t) => t.key === k),
        )
        if (keys.length) music[field] = keys
      }
    }
    if (params.get('mpkKit') === '1' && music.surfaces.includes('mpkMini3') && goals.has('synth')) {
      midiOptions.ports.mpkMini3 = { channel: 0, cc: 1, kit: true }
    }
    clearTimeout(startup)
    if (step === 2) renderMusic()
    enterPlayer()
    return
  }
  const receive = calls.get(id)
  if (!receive) return
  calls.delete(id)
  clearTimeout(receive.timer)
  if (error) receive.reject(Error(error))
  else receive.resolve(result)
})
function request(action, data) {
  const id = ++serial
  const response = new Promise((resolve, reject) => {
    const timer = setTimeout(
      () => {
        calls.delete(id)
        reject(Error('The compiler took too long. Retry with fewer layers.'))
      },
      action === 'plan' ? 15000 : 210000,
    )
    calls.set(id, { resolve, reject, timer })
    frame.contentWindow.postMessage({ kind: 'wizard-command', action, id, data }, standard.origin)
  })
  return { id, response }
}
const startup = setTimeout(
  () =>
    warn(
      'The firmware catalogue is unavailable. You can still choose hardware and download its YAML. Reload to reconnect.',
    ),
  15000,
)
document.body.append(frame)

function summary() {
  const box = $('summary')
  box.replaceChildren()
  function line(title, text) {
    if (!text) return
    const row = element('div')
    row.append(element('strong', title), info(text))
    box.append(row)
  }
  line('Goals', [...goals].map((k) => purposes[k]?.[0] ?? labels[k]).join(' · '))
  if (rows.length) line('Hardware', names(rows) + (edited ? ' · edited' : ''))
  if (step >= 2 && catalogue) {
    for (const [key, name] of [
      ['surfaces', 'Surfaces'],
      ['midi', 'MIDI tools'],
      ['sounds', 'Available sounds'],
      ['effects', 'Available inserts'],
    ]) {
      if (!goals.has('synth') && ['sounds', 'effects'].includes(key)) continue
      line(
        name,
        selection()
          [key].map((id) => catalogue[key].find((t) => t.key === id).name)
          .join(key === 'midi' ? ' → ' : ' · ') || (key === 'surfaces' ? 'MIDI input' : ''),
      )
    }
    if (goals.has('seq'))
      line('Sequencer', music.tempo + (music.overdub ? ' BPM · Overdub' : ' BPM · Live'))
  }
  if (step === 2 && catalogue) musicChecks(selection())
  $('estimate').textContent = rows.length ? price(rows) : ''
}
function stop() {
  source?.stop()
  source = null
}
let direct = recipe && params.get('play') === '1'
function enterPlayer() {
  if (direct && step === 1 && isRecipe(rows) && hardware && catalogue) {
    direct = false
    if (midiOptions.ports.mpkMini3?.kit) renderMusic()
    show(3)
  }
}
function invalidate() {
  live?.dispose()
  live = null
  $('stage').hidden = true
  $('compiling').hidden = true
  version++
  stop()
  running = preparing = false
  plan = preview = image = null
  resident = null
  $('sendRack').hidden = true
  $('uf2').hidden = $('again').hidden = $('keys').hidden = true
  $('built').textContent = ''
  $('signal').setAttribute('d', '')
  unlocked = Math.min(unlocked, step)
  navigation()
}
function navigation() {
  $('steps').replaceChildren(
    ...steps.map((label, i) => {
      const li = element('li')
      const b = button(i + 1 + ' ' + label, () => show(i))
      b.disabled = i > unlocked
      if (step === i) b.setAttribute('aria-current', 'step')
      li.append(b)
      return li
    }),
  )
  $('back').hidden = !step
  $('next').hidden = step === 3
  $('next').textContent = ['Choose hardware →', 'Choose music →', 'Review rack →'][step] || ''
  $('next').disabled =
    step === 0
      ? !Object.keys(purposes).some((k) => goals.has(k))
      : step === 1
        ? !hardware
        : !catalogue || (goals.has('synth') && !music.sounds.length) || !validTempo()
  summary()
}
function show(index) {
  warn()
  if (index !== step) {
    showCheck(false)
    stop()
    if (step === 3) invalidate()
    if (index !== 1) direct = false
  }
  step = index
  unlocked = Math.max(unlocked, index)
  sections.forEach((id, i) => {
    $(id).hidden = step !== i
  })
  if (step === 1) {
    renderOptions()
    if (hardware) showShopping()
  }
  if (step === 2) renderMusic()
  if (step === 3) review()
  navigation()
  $(sections[step]).querySelector('h1').focus({ preventScroll: true })
  window.scrollTo(0, 0)
}
$('next').onclick = () => show(step + 1)
$('back').onclick = () => show(step - 1)
$('restart').onclick = () => location.assign('wizard.html')
for (const [key, label] of Object.entries(labels)) {
  const main = purposes[key]
  const b = button(
    main?.[0] || label,
    () => {
      if (goals.has(key)) goals.delete(key)
      else goals.add(key)
      b.setAttribute('aria-pressed', String(goals.has(key)))
      if (key === 'monitor') {
        if (goals.has(key) && !music.midi.length) music.midi.push('filter')
        else if (!goals.has(key) && music.midi.length === 1 && music.midi[0] === 'filter')
          music.midi = []
      }
      stopEditor?.()
      imported = null
      rows = []
      hardware = null
      edited = false
      invalidate()
    },
    goals.has(key),
  )
  if (main) b.append(element('span', main[1]))
  b.dataset.goal = key
  const common = ['host', 'pc', 'duo', 'hub', 'usb', 'audio', 'screen', 'strip']
  $(main ? 'uses' : common.includes(key) ? 'extras' : 'additional').append(b)
  if (goals.has(key) && !main && !common.includes(key)) $('more').open = true
}
const nativeUSB = () => rows.length === 1 && ['zero', 'zeroM', 'pico'].includes(rows[0].code)
const piZero = () => rows.length === 1 && rows[0].code === 'pi2040'
const performanceOption = (rs) =>
  isRecipe(rs) ? recipe.number === '33' : boardLiveTarget(rs, [...goals])
const candidates = () => {
  const wants = [...goals]
  const fits = (rs) => !problem(rs) && !missing(rs, wants).length
  const count = Number($('quantity').value)
  const simple = [...items.keys()]
    .filter((code) => code !== recipe?.code)
    .map((code) => [goals.has('bank') && modules.includes(code) ? { code, qty: count } : kit(code)])
    .filter(fits)
  const preferences = goals.has('bridge')
    ? ['usbA', 'usbC', 'picoUsb', 'feather', 'fruit', 'duo']
    : ['pico2', 'pico', 'hat', 'fruit', 'round', 'strip']
  function rank(rs) {
    if (performanceOption(rs)) return -1
    if (rs.length === 1 && preferences.includes(rs[0].code)) return preferences.indexOf(rs[0].code)
    const c = coverage(rs)
    return 100 + c.total + 1e6 * Number(!!c.unpriced)
  }
  if (recipe && imported) return [imported]
  const choices = simple.sort((a, b) => rank(a) - rank(b))
  if (!choices.length || goals.has('duo') || goals.has('tdm')) {
    const pairs = []
    const codes = [...items.keys()]
      .filter((code) => code !== recipe?.code)
      .filter((code) => !simple.some((s) => s[0].code === code) && code !== 'duo')
    for (const [i, left] of codes.entries())
      for (const right of codes.slice(i)) {
        const pair = right === left ? [{ code: left, qty: 2 }] : [kit(left), kit(right)]
        if (fits(pair)) pairs.push(pair)
      }
    choices.push(...pairs.sort((a, b) => rank(a) - rank(b)))
  }
  if (imported) choices.unshift(imported)
  return [...new Map(choices.map((rs) => [names(rs), rs])).values()]
}
function stock(rs) {
  return (
    rs.length === 1 &&
    rs[0].qty === 1 &&
    ['pico', 'pico2', 'picoH', 'picoAudio', 'picoUsb', 'playback'].includes(rs[0].code)
  )
}
const qty = $('quantity')
qty.replaceChildren(...Array.from({ length: 10 }, (_, i) => new Option(String(i + 1), i + 1)))
qty.value = imported?.length === 1 ? imported[0].qty : 2
$('mount').value = mount
function changeAssembly() {
  stopEditor?.()
  imported =
    rows.length === 1 && modules.includes(rows[0].code)
      ? [{ code: rows[0].code, qty: Number(qty.value) }]
      : null
  hardware = null
  rows = []
  edited = false
  mount = $('mount').value
  invalidate()
  renderOptions()
}
qty.onchange = $('mount').onchange = changeAssembly
function renderOptions() {
  showCheck(false)
  $('assembly').hidden = !goals.has('bank')
  const options = candidates()
  $('suggestions').replaceChildren()
  $('matches').replaceChildren(
    ...options.map((rs, i) => new Option(names(rs) + ' · ' + price(rs), i)),
  )
  $('others').hidden = options.length < 2
  $('matches').onchange = () => choose(options[$('matches').selectedIndex])
  if (!options.length) {
    $('suggestions').append(
      info(
        'No single product or pair covers these choices. Go back and remove an optional feature.',
        'caution',
      ),
    )
    $('shopping').replaceChildren()
    $('edits').textContent = ''
    $('hardwareYaml').disabled = $('edit').disabled = true
    return
  }
  const selected = options.findIndex((rs) => names(rs) === names(rows))
  const active = selected < 0 ? 0 : selected
  $('matches').selectedIndex = active
  for (const [i, rs] of options.entries()) {
    if (i >= 4 && i !== active) continue
    const b = button(names(rs), () => choose(rs), i === active)
    b.append(
      element(
        'span',
        price(rs) +
          ' · ' +
          (performanceOption(rs)
            ? 'Performance UF2'
            : stock(rs)
              ? 'Stock USB test image'
              : 'Plan & simulate'),
      ),
    )
    b.dataset.board = rs.map((r) => r.code).join('-')
    $('suggestions').append(b)
  }
  if (!hardware && selected < 0) choose(options[active])
}
async function choose(next) {
  if (hardware && names(rows) === names(next)) return
  stopEditor?.()
  warn()
  rows = next
  hardware = null
  edited = false
  invalidate()
  const token = version
  renderOptions()
  $('shopping').replaceChildren(info('Checking GPIO and USB assignments…'))
  $('hardwareYaml').disabled = $('edit').disabled = true
  $('edits').textContent = ''
  try {
    const result = isRecipe(rows)
      ? await makeBench(recipe, sideHeaders, { boardLive: recipe.number === '33' })
      : await makeDesign(rows, [...goals], mount)
    if (token !== version) return
    hardware = result
    showShopping()
    enterPlayer()
  } catch (e) {
    if (token === version) warn(e.message)
  }
}
function showShopping() {
  showCheck(piZero() && !edited)
  const { design, check } = hardware
  const h = check.hardware
  const box = $('shopping')
  box.replaceChildren(element('h2', 'What to buy'))
  const bin = isRecipe(rows)
  if (bin) {
    box.replaceChildren(element('h2', price(rows)))
    const details = design.extensions?.bench
    if (sideHeaders) box.append(info('RP2040-Zero · side headers only · GP9–13 open'))
    if (details)
      box.append(info(details.bom.join(' · ')), info(details.scope, 'fine'), info(limits, 'fine'))
    if (quote.extra.length) box.append(info('Also budget for ' + quote.extra.join(', '), 'fine'))
  }
  const ul = element('ul')
  for (const row of rows) {
    const item = items.get(row.code),
      li = element('li'),
      line = element('div', '', 'stat'),
      link = element('a', names([row]) + ' ↗')
    link.href = item.url
    link.target = '_blank'
    link.rel = 'noreferrer'
    line.append(link, element('b', price([row])))
    li.append(line)
    for (const part of item.parts || []) {
      const sub = element('div', '', 'stat fine')
      const a = element('a', part.name + ' ↗')
      a.href = part.url
      a.target = '_blank'
      a.rel = 'noreferrer'
      sub.append(a, element('span', usd(part.cents * row.qty)))
      li.append(sub)
    }
    li.append(info(item.note))
    ul.append(li)
  }
  const gaps = missing(rows, [...goals])
  if (gaps.length)
    box.append(
      info(
        'Your Board Finder selection is missing ' +
          gaps.map((k) => labels[k]).join(', ') +
          '. Choose a matching option before buying.',
        'caution',
      ),
    )
  box.append(
    ul,
    info(
      bin
        ? 'Open the build name for the original wire list. Check any edits in Hardware Designer.'
        : 'USD for listed parts only. Allow for power, cables, shipping and external controllers.',
      'fine',
    ),
  )
  const f = coverage(rows).features
  const extras = []
  if (goals.has('sd')) extras.push('microSD card')
  if (goals.has('usb')) extras.push('compatible USB audio adapter')
  if (
    ((performanceOption(rows) && !nativeUSB()) ||
      goals.has('expand') ||
      (goals.has('bridge') && f.has('host'))) &&
    !f.has('hub') &&
    !(bin && recipe.fit.includes('hub'))
  )
    extras.push(
      performanceOption(rows)
        ? piZero()
          ? 'external hub if using multiple USB devices'
          : 'external hub for the keyboard and sound card'
        : 'powered hub for multiple USB instruments',
    )
  if (
    goals.has('synth') &&
    !goals.has('usb') &&
    !f.has('audio') &&
    !f.has('dac') &&
    !(bin && recipe.fit.includes('usb'))
  )
    extras.push('an audio destination for standalone playback')
  if (extras.length) box.append(info('Also budget for ' + extras.join(', ') + '.'))
  if (mount !== 'Separate boards')
    box.append(info(mount + ' · allow for mounting hardware, sockets and wiring.', 'fine'))
  if (design.extensions?.boardGuide?.transport)
    box.append(info(design.extensions.boardGuide.transport, 'caution'))
  box.append(
    info(
      !check.requiresReview && nativeUSB() && performanceOption(rows)
        ? 'Native USB device. Choose a MIDI surface and a sound to load a rack over serial. Use Board Live for virtual instruments and monitoring.'
        : !check.requiresReview && piZero() && performanceOption(rows)
          ? 'Choose a MIDI instrument and a sound. Use J1 for installation, Board Live and stereo audio to the computer. Connect MIDI instruments directly or through a hub on J2. The USB DAC is optional. The microSD slot is mapped separately from the synth sounds.'
          : !check.requiresReview &&
              design.components.some(
                (c) => c.id === design.primary && c.profile === 'bench_usbC',
              ) &&
              design.components.some(
                (c) =>
                  c.profile === 'usbHost' &&
                  c.usb?.controller === 'pio' &&
                  c.usb.connector === 'USB-C 9',
              ) &&
              design.components.some(
                (c) => c.usb?.connector === 'USB-C 6' && c.profile === 'usbDevice',
              )
            ? 'Choose a MIDI instrument and a sound. Connect the hub to port 9. Port 6 is for Board Live.'
            : stock(rows) && !check.requiresReview && h.processors.length === 1
              ? 'A USB serial test build is available. It runs the local rack. Hardware drivers are separate.'
              : 'Plan and simulate this setup. No board-specific UF2 is available here.',
      'caution',
    ),
  )
  box.append(
    info(
      design.name +
        ' · ' +
        h.processors.length +
        ' CPU(s) · ' +
        h.processors.reduce((sum, c) => sum + c.gpio.length, 0) +
        ' GPIOs in the profile.',
      'fine',
    ),
  )
  const advice = design.extensions?.boardGuide?.review || []
  if (advice.length) {
    const details = element('details')
    details.append(element('summary', bin ? 'Assembly notes' : 'What to check before buying'))
    for (const text of advice) details.append(info(text, 'fine'))
    box.append(details)
  }
  for (const msg of h.review) box.append(info(msg, 'caution'))
  $('hardwareYaml').disabled = $('edit').disabled = false
  $('edits').textContent = edited
    ? 'Hardware edits applied. Prices refer to the original selection.'
    : 'Ready to continue. To change the wiring, open Hardware Designer and choose Use in wizard.'
  navigation()
}
$('hardwareYaml').onclick = $('finalHardware').onclick = () =>
  download(hardware.file, 'hardware.yaml')
$('edit').onclick = () => {
  stopEditor?.()
  const original = hardware
  $('edits').textContent =
    'Use “Use in wizard” in the other tab to bring your edits back. You can also continue with the current design.'
  stopEditor = sendDesign(original.file, 'guide-design', missed, async (file) => {
    try {
      const design = await readDesign(file)
      const check = firmwareInput(design)
      if (original !== hardware) return
      if (
        design.primary !== original.design.primary ||
        design.components.find((c) => c.id === design.primary)?.profile !==
          original.design.components.find((c) => c.id === design.primary)?.profile
      )
        throw Error('The primary board changed. Select that board in the wizard first.')
      if (!check.hardware.processors.some((p) => p.id === design.primary))
        throw Error('The primary processor is missing.')
      hardware = { file, design, check }
      edited = true
      step = 1
      invalidate()
      show(1)
    } catch (e) {
      warn(e.message)
    }
  })
}
function validTempo() {
  return (
    !goals.has('seq') || (Number.isInteger(music.tempo) && music.tempo >= 30 && music.tempo <= 300)
  )
}
function hasHost() {
  const actual = hardware?.check.hardware.processors.some((p) =>
    p.usb?.ports?.some((port) => port.role === 'host'),
  )
  return actual || (!edited && coverage(rows).features.has('host'))
}
let layerIndex = 0
const wavSettings = []
const isWav = (k) => k.startsWith('sound.wav-')
function updateWav() {
  const view = $('wavEditor')
  if (!view) return
  const lists = music.layerLists ?? [music.sounds]
  view.replaceChildren()
  lists.forEach((list, i) => {
    if (!list.some(isWav)) return
    const stream = list.filter(isWav).every((k) => k === 'sound.wav-stream')
    const settings = (wavSettings[i] ??= { path: '', root: 60, kib: stream ? 16 : 32 })
    attachSample(view, settings, music.layerLists ? i + 1 : 0, invalidate, request, stream)
  })
}
function collectLayers() {
  if (music.layerLists) music.sounds = [...new Set(music.layerLists.flat())]
}
function layerPicker(box) {
  const toolbar = element('div', '', 'actions layerPicker')
  const lists = music.layerLists
  const redraw = () => {
    collectLayers()
    invalidate()
    renderMusic()
  }
  if (!lists) {
    toolbar.append(
      button('Choose instruments per layer', () => {
        music.layerLists = [[...music.sounds]]
        layerIndex = 0
        redraw()
      }),
    )
  } else {
    lists.forEach((list, i) =>
      toolbar.append(
        button(
          'Layer ' + (i + 1) + ' · ' + list.length,
          () => {
            layerIndex = i
            renderMusic()
          },
          layerIndex === i,
        ),
      ),
    )
    if (lists.length < 4)
      toolbar.append(
        button('+ Add layer', () => {
          layerIndex = lists.push([]) - 1
          redraw()
        }),
      )
    if (lists.length > 1)
      toolbar.append(
        button('Remove layer ' + (layerIndex + 1), () => {
          lists.splice(layerIndex, 1)
          wavSettings.splice(layerIndex, 1)
          layerIndex = Math.min(layerIndex, lists.length - 1)
          redraw()
        }),
      )
    toolbar.append(
      button('Use one shared list', () => {
        const clips = lists.flatMap((list, i) => (list.some(isWav) ? [wavSettings[i]] : []))
        if (
          clips.length > 1 &&
          !confirm('A shared list uses one WAV for all layers. Keep the first sample?')
        )
          return
        wavSettings.splice(0, wavSettings.length, ...clips.slice(0, 1))
        music.registers = lists.length
        delete music.layerLists
        redraw()
      }),
    )
  }
  box.append(toolbar)
  if (lists) {
    const overview = element('div', '', 'layerLists')
    for (const [i, list] of lists.entries()) {
      const line = element('p', '', i === layerIndex ? 'chosen' : 'fine')
      line.append(
        element('strong', 'Layer ' + (i + 1) + ' · '),
        list.map((k) => catalogue.sounds.find((s) => s.key === k)?.name).join(' · ') ||
          'Choose at least one instrument below.',
      )
      overview.append(line)
    }
    box.append(overview)
    return overview
  }
}
let mappings
const midiOptions = { ports: {} }
function renderMusic() {
  const box = $('musical')
  box.replaceChildren()
  if (!catalogue) {
    box.append(info('Opening the Firmware Designer catalogue…'))
    return
  }
  mappings = mappingEditor(catalogue, music, goals.has('synth'), hasHost(), invalidate, midiOptions)
  function group(key, title, description) {
    box.append(element('h2', title), info(description))
    const overview = key === 'sounds' && layerPicker(box)
    const entries = key === 'sounds' && music.layerLists ? music.layerLists[layerIndex] : music[key]
    const picked = info('', 'chosen')
    picked.hidden = !!overview
    box.append(picked)
    const all = element('div')
    const chips = element('div', '', 'chips')
    const buttons = new Map()
    function update() {
      for (const [id, b] of buttons) b.setAttribute('aria-pressed', String(entries.includes(id)))
      const chosen = entries.map((id) => catalogue[key].find((t) => t.key === id).name)
      if (overview)
        overview.children[layerIndex].lastChild.textContent =
          chosen.join(' · ') || 'Choose at least one instrument below.'
      picked.textContent =
        chosen.join(key === 'midi' ? ' → ' : ' · ') ||
        (key === 'sounds'
          ? 'Pick at least one sound.'
          : key === 'surfaces'
            ? 'Standard MIDI input'
            : '')
    }
    for (const t of catalogue[key]) {
      const b = button(t.name, () => {
        const i = entries.indexOf(t.key)
        if (i < 0) entries.push(t.key)
        else entries.splice(i, 1)
        collectLayers()
        invalidate()
        update()
        mappings.draw()
        if (isWav(t.key)) updateWav()
      })
      b.dataset.module = t.key
      if (key === 'sounds') {
        const family = t.family || 'Other'
        let list = [...all.children].find((el) => el.dataset.family === family)
        if (!list) {
          list = element('details')
          list.dataset.family = family
          list.append(element('summary', family), element('div', '', 'chips'))
          all.append(list)
        }
        if (entries.includes(t.key)) list.open = true
        list.lastChild.append(b)
      } else chips.append(b)
      buttons.set(t.key, b)
    }
    if (key === 'sounds') {
      const search = element('input')
      search.type = 'search'
      search.placeholder = 'Find a sound'
      search.setAttribute('aria-label', 'Find a sound')
      search.oninput = () => {
        const term = search.value.trim().toLowerCase()
        for (const b of buttons.values()) b.hidden = !b.textContent.toLowerCase().includes(term)
        for (const list of all.children) {
          list.hidden = ![...list.lastChild.children].some((b) => !b.hidden)
          if (!list.hidden && term) list.open = true
        }
      }
      box.append(search, all)
    } else box.append(chips)
    update()
  }
  group(
    'surfaces',
    'What will you play?',
    performanceOption(rows)
      ? 'Select the MIDI instruments you want to use. Map connected ports to these profiles in Board Live. For a performance UF2 include at least one instrument and one sound.'
      : 'Choose one or more surfaces. With USB host, connect a real controller in Try & build using Web MIDI. Keep standard MIDI for one unnamed input.',
  )
  if (goals.has('seq')) {
    const label = element('label', 'Sequencer tempo ')
    const input = element('input')
    input.type = 'number'
    input.min = 30
    input.max = 300
    input.value = music.tempo
    input.oninput = () => {
      music.tempo = Number(input.value)
      invalidate()
    }
    label.append(input, ' BPM · 30–300')
    const overdub = element('input')
    overdub.type = 'checkbox'
    overdub.id = 'rackOverdub'
    overdub.checked = music.overdub
    overdub.onchange = () => {
      music.overdub = overdub.checked
      invalidate()
    }
    const record = element('label')
    record.append(overdub, ' Record and repeat every note automatically')
    box.append(
      label,
      record,
      element(
        'p',
        'Leave this off to play live. Use the controller to record a sequence. Turning it on continuously overdubs the 32 steps.',
      ),
    )
  }
  if (goals.has('synth')) {
    group(
      'sounds',
      'Choose your sound',
      'Use a shared list or give each layer its own instruments. Pick a layer and tap a sound. Solo plays that layer alone. Layer keeps the others playing.',
    )
    const wav = element('div')
    wav.id = 'wavEditor'
    box.append(wav)
    updateWav()
    group(
      'effects',
      'Add effects',
      'Switch each insert during play. One selected effect starts on. With several, start dry. Single picks one effect. Chain combines them in selection order.',
    )
  }
  group(
    'midi',
    'Shape the notes',
    'These tools change the notes before the sound. A bridge also sends the original notes to a separate output.',
  )
  mappings.draw()
  box.append(mappings.box)
  navigation()
}
function selection() {
  const synth = goals.has('synth')
  const mapping = mappings?.options()
  const sounds = synth ? [...music.sounds] : []
  if (mapping?.mpkKit && !sounds.includes('sound.kit')) sounds.push('sound.kit')
  return {
    ...music,
    ...mapping,
    sounds,
    samples: sounds.some(isWav) ? wavSettings : undefined,
    layerLists: synth
      ? music.layerLists?.map((list) => list.filter((k) => !mapping?.mpkKit || k !== 'sound.kit'))
      : undefined,
    effects: synth ? music.effects : [],
    tempo: goals.has('seq') ? music.tempo : 120,
    sequence: goals.has('seq'),
    overdub: goals.has('seq') && music.overdub,
    bridge: goals.has('bridge'),
  }
}
function boardLimits(options) {
  const warnings = []
  if (options.sounds.some(isWav) && !piZero())
    warnings.push(
      'WAV layers can use local files in the browser. The microSD firmware driver is available on RP2040-PiZero.',
    )
  if (!performanceOption(rows)) return warnings
  const active = options.surfaces
  const supported = (k) =>
    ['apc', 'apcMk2', 'mpkMini3', 'circuitTracks', 'midiKeys', 'pads8', 'microFreak'].includes(k)
  if (!active.some(supported) || !options.sounds.length)
    warnings.push(
      'To build a performance UF2, select a supported MIDI instrument and at least one sound.',
    )
  const virtual = active.filter((k) => !supported(k))
  if (virtual.length)
    warnings.push(
      virtual.map((k) => catalogue.surfaces.find((t) => t.key === k).name).join(', ') +
        ' · simulation only. This firmware has no input for these controls.',
    )
  return warnings
}
function musicChecks(options) {
  const box = $('musicChecks')
  box.replaceChildren()
  if (options.overdub && options.tempo >= 30 && options.tempo <= 300)
    box.append(
      info(
        'Continuous overdub · Notes repeat every ' +
          (480 / options.tempo).toFixed(2) +
          ' seconds. Turn off automatic recording for live playing.',
        'caution',
      ),
    )
  const sounds = options.sounds.filter((k) => !options.mpkKit || k !== 'sound.kit')
  if (sounds.length) {
    const layers = options.layerLists?.length ?? Math.min(sounds.length, options.registers)
    if (options.layerLists?.some((l) => !l.length))
      box.append(info('Choose a sound for each layer. Kit on MPK pads is separate.', 'caution'))
    const start = catalogue.sounds.find((t) => t.key === sounds[0]).name
    const bank =
      sounds.length > 16 && options.surfaces.some((k) => k === 'apc' || k === 'apcMk2')
        ? ' Use Next bank on the APC for programs 17 and above.'
        : ''
    box.append(
      info(
        sounds.length +
          (sounds.length === 1 ? ' sound choice · ' : ' sound choices · ') +
          layers +
          (layers === 1 ? ' register · starts on ' : ' simultaneous registers · starts on ') +
          start +
          '.' +
          (options.mpkKit
            ? ' Only Kit is assigned to MPK pads on channel 10. Other percussion stays in the sound list.'
            : '') +
          bank,
        'fine',
      ),
    )
  }
  if (options.midi.includes('filter')) {
    const range = catalogue.midi.find((t) => t.key === 'filter')?.range
    if (range)
      box.append(
        info(
          'MIDI filter passes notes ' +
            range.join('–') +
            ' to the sound registers. Deselect it to use the full keyboard range.',
          'fine',
        ),
      )
  }
  if (performanceOption(rows) && options.bridge)
    box.append(
      info(
        'USB MIDI · The rack sends its MIDI monitor output to the PC on ' +
          (piZero() ? 'J1' : 'port 6') +
          '. The first MIDI port carries the rack. Each USB MIDI interface also has a direct port. Assign inputs in Board Live.',
        'fine',
      ),
    )
  for (const text of boardLimits(options)) box.append(info(text, 'caution'))
}
function enable() {
  for (const id of ['listen', 'compileRack', 'again'])
    $(id).disabled = running || !plan || !!plan.reasons.length
  $('compileRack').disabled ||= !plan?.canBuild || preparing
  for (const key of $('keys').children) key.disabled = running
  $('rack').disabled = !plan
  $('project').disabled = !plan?.project
  $('openFW').disabled = !plan
}
async function review() {
  invalidate()
  const token = version
  $('test').querySelector('h1').textContent = isRecipe(rows) ? recipe.name : 'Play your rack'
  const options = selection()
  const boardChecks = $('boardChecks')
  boardChecks.replaceChildren()
  const ready = prepareStage(
    standard,
    options.surfaces.some((k) => k === 'apc' || k === 'apcMk2'),
  ).catch((error) => ({ error }))
  enable()
  $('checks').replaceChildren()
  $('route').textContent = 'Checking the rack with Firmware Designer…'
  $('result').textContent = $('scope').textContent = $('projectNote').textContent = ''
  try {
    const { id, response } = request('plan', { selection: selection(), hardware: hardware.file })
    const result = await response
    if (token !== version) return
    plan = result
    planId = id
    $('route').textContent = 'Rack modules · ' + result.chain.join(' · ')
    $('result').textContent =
      'Run a half-second phrase locally. MIDI-only racks show output notes instead of playing audio.'
    const m = result.memory
    const checks = $('checks')
    checks.append(
      info(
        'Estimated processing time ' +
          Math.ceil(result.time) +
          ' of 667 µs per block · ' +
          Math.ceil(m.reservedBytes / 1024) +
          ' of ' +
          m.sramBytes / 1024 +
          (result.performance
            ? ' KiB estimated before linking USB and controller code.'
            : ' KiB RAM reserved.'),
        'fine',
      ),
    )
    const issues = [...result.notes]
    if (isRecipe(rows) && hardware.design.extensions?.bench)
      issues.push(hardware.design.extensions.bench.scope)
    if (result.time > 32000 / 48)
      issues.push(
        'One core may miss the audio deadline. Try fewer simultaneous registers or effects.',
      )
    if (result.reasons.length)
      issues.push('Simplify the rack or open Firmware Designer to adjust the allocation.')
    const features = coverage(rows).features
    for (const key of missing(rows, [...goals]))
      issues.push('Missing hardware feature · ' + labels[key])
    if (
      music.surfaces.some(
        (k) =>
          ['apc', 'apcMk2', 'launchpad', 'p85'].includes(k) ||
          catalogue.surfaces.find((t) => t.key === k)?.usbMidi,
      ) &&
      !hasHost()
    )
      issues.push(
        'For a directly connected USB controller, select USB host in Goals. A computer can route MIDI separately.',
      )
    if (
      music.surfaces.includes('lcd') &&
      !(isRecipe(rows) && recipe.fit.includes('hat')) &&
      !rows.some((r) => ['hat', 'linux2'].includes(r.code))
    )
      issues.push('The LCD HAT mapping expects a matching panel. Check the hardware selection.')
    if (hardware.design.extensions?.boardGuide?.transport)
      issues.push(hardware.design.extensions.boardGuide.transport)
    const blockers = result.reasons.length || result.review.length
    if (blockers)
      boardChecks.append(
        info(
          'Check the rack before building. ' + [...result.reasons, ...result.review].join(' '),
          'caution',
        ),
      )
    else if (result.performance) {
      const margin = 32000 / 48 - result.time
      boardChecks.append(
        info(
          'Rack estimate · ' +
            result.time.toFixed(1) +
            ' of 666.7 µs per block. ' +
            (margin >= 0
              ? margin.toFixed(1) + ' µs left before controller and USB work.'
              : 'The rack exceeds the estimated block time.') +
            ' Actual timing needs a board test.',
          margin < 0 ? 'caution' : 'fine',
        ),
      )
    }
    for (const text of boardLimits(options)) boardChecks.append(info(text, 'caution'))
    for (const text of issues) checks.append(info(text, 'caution'))
    $('projectNote').textContent = result.project
      ? 'The firmware project includes your editable rack, settings and hardware YAML.'
      : 'Simulation uses a Pico 2 reference budget. Open the musical rack separately in Firmware Designer. This processor has no firmware target.'
    $('compileRack').textContent = result.performance
      ? 'Build performance firmware'
      : 'Build test firmware'
    $('scope').textContent = result.performance
      ? (nativeUSB()
          ? 'RP2040 USB · Connect the native port to Board Live. USB audio capture is available without a host socket.'
          : piZero()
            ? 'RP2040-PiZero · J2 supports a hub with up to seven devices, including an optional 48 kHz UAC1 output. Use J1 for stereo USB recording, Board Live monitoring and virtual inputs. Choose a sampler to play from microSD.'
            : 'WS34641 · Port 9 supports a hub with up to seven devices, including an optional UAC1 sound card. Board Live on port 6 provides audio monitoring and virtual inputs.') +
        (piZero() || nativeUSB()
          ? ' After building, choose Load rack over USB to run it until reset, or use the UF2 for startup.'
          : ' Open Firmware Designer for installation controls.') +
        (options.bridge
          ? nativeUSB()
            ? ' Use native USB for MIDI input and rack output.'
            : ' USB MIDI on ' +
              (piZero() ? 'J1' : 'port 6') +
              ' carries the rack output to the PC. Use the direct MIDI ports to reach individual instruments.'
          : '')
      : result.canBuild
        ? 'This creates a ' +
          (result.target === 'rp2350' ? 'Pico 2' : 'Pico') +
          ' USB serial test image of the local rack. USB MIDI routing, physical surfaces, audio hardware and remote processors require separate firmware support.'
        : performanceOption(rows)
          ? 'Return to Music and choose a MIDI instrument and a sound. Check the hardware routes and any rack warnings above.'
          : 'No test image for this configuration. Choose a stock Pico or Pico 2 with a valid local rack to build a UF2.'
    preparing = !!result.performance
    enable()
    const loading = await ready
    if (token !== version || step !== 3) return
    try {
      if (loading?.error) throw loading.error
      if (result.reasons.length) throw Error(result.reasons.join(' '))
      $('compiling').hidden = false
      const binary = await request('live', { plan: id }).response
      if (token !== version || step !== 3) return
      const player = await preparePlayer(binary)
      if (token !== version || step !== 3) {
        player.close()
        return
      }
      live = createStage(options, catalogue, download, stop, player, {
        ...result,
        board: isRecipe(rows) ? boards[recipe.board] : names(rows),
        host: hasHost(),
        tdm: !!hardware.design.extensions?.boardGuide?.transport,
      })
      $('stage').hidden = false
      if (matchMedia('(max-width: 700px)').matches) $('test').scrollIntoView({ block: 'start' })
    } catch (e) {
      if (token === version) warn('Live instrument unavailable. ' + e.message)
    } finally {
      if (token === version) {
        $('compiling').hidden = true
        preparing = false
        enable()
      }
    }
  } catch (e) {
    if (token === version) {
      $('route').textContent = 'Could not prepare this rack.'
      warn(e.message)
    }
  }
}
function play() {
  stop()
  if (!preview?.peak || !audio || live?.muted()) return
  live?.panic()
  const buffer = audio.createBuffer(1, preview.audio.length, 48000)
  buffer.copyToChannel(preview.audio, 0)
  source = audio.createBufferSource()
  source.buffer = buffer
  const gain = audio.createGain()
  gain.gain.value = 0.35
  gain.gain.setTargetAtTime(0, audio.currentTime + 0.455, 0.01)
  source.connect(gain)
  gain.connect(audio.destination)
  source.start()
}
function display(result) {
  preview = result
  const path = []
  const samples = result.audio
  for (let x = 0; x < 640; x++) {
    const start = Math.floor((x * samples.length) / 640),
      end = Math.floor(((x + 1) * samples.length) / 640)
    let min = 0,
      max = 0
    for (let n = start; n < end; n++) {
      min = Math.min(min, samples[n])
      max = Math.max(max, samples[n])
    }
    path.push('M' + x + ' ' + Math.round(47 - 44 * max) + 'V' + Math.round(47 - 44 * min))
  }
  $('keys').hidden = false
  $('trace').hidden = !result.peak
  $('signal').setAttribute('d', path.join(''))
  $('again').hidden = !result.peak || !audio
  const notes = result.midi.map(
    (n) =>
      ['C', 'C♯', 'D', 'D♯', 'E', 'F', 'F♯', 'G', 'G♯', 'A', 'A♯', 'B'][n % 12] +
      (Math.floor(n / 12) - 1),
  )
  $('result').textContent = [
    '750 blocks simulated',
    result.peak ? 'Audio peak ' + Math.round(result.peak * 1000) / 10 + '%' : 'Silent audio',
    notes.length ? 'First MIDI block · ' + notes.join(' + ') : '',
    result.peak && !audio ? 'Run the compiled test to listen.' : '',
  ]
    .filter(Boolean)
    .join(' · ')
}
async function run(action, note) {
  if (running || !plan) return
  const token = version
  running = true
  enable()
  warn()
  stop()
  live?.panic()
  const build = action === 'build'
  if (build) {
    image = null
    resident = null
    $('sendRack').hidden = true
    $('uf2').hidden = true
    $('built').textContent = 'Preparing firmware…'
  }
  $('result').textContent =
    action === 'note'
      ? 'Playing a note…'
      : build
        ? 'Checking the WebAssembly replay and linking the board image…'
        : 'Compiling the rack to WebAssembly…'
  try {
    if (!build && goals.has('synth') && window.AudioContext) {
      audio ??= new AudioContext()
      await audio.resume()
    }
    if (token !== version) return
    const data = await request(action, { plan: planId, note }).response
    if (token !== version) return
    display(data)
    if (build) {
      image = data.uf2
      resident = data.resident
      $('sendRack').hidden = !resident || !navigator.serial
      $('built').textContent =
        'UF2 ready · ' +
        data.slots +
        ' slots · ' +
        image.size.toLocaleString('en-US') +
        ' bytes. Downloading does not install it.'
      if (data.memory) {
        if (data.bridge !== undefined)
          $('built').textContent +=
            data.bridge === 1
              ? ' USB MIDI bridge · direct rack events on ' + (piZero() ? 'J1' : 'port 6') + '.'
              : data.bridge === 2
                ? ' USB MIDI bridge · processed notes on channel 1 only.'
                : ' USB MIDI bridge off.'
        const { reserved, sram } = data.memory
        const linked =
          'Linked SRAM including USB and runtime · ' +
          reserved.toLocaleString('en-US') +
          ' of ' +
          sram.toLocaleString('en-US') +
          ' B reserved · ' +
          (sram - reserved).toLocaleString('en-US') +
          ' B free.'
        $('built').textContent += ' ' + linked
        $('checks').firstElementChild.textContent = linked
      }
      $('uf2').hidden = false
    } else play()
  } catch (e) {
    if (token === version) {
      $('result').textContent = e.message
      if (build) $('built').textContent = 'Build failed. ' + e.message
      else warn(e.message)
    }
  } finally {
    if (token === version) {
      running = false
      enable()
    }
  }
}
for (const [index, key] of ['C', 'D', 'E', 'F', 'G', 'A', 'B', 'C⁺'].entries()) {
  $('keys').append(button(key, () => run('note', [48, 50, 52, 53, 55, 57, 59, 60][index])))
}
$('listen').onclick = () => run('play')
$('again').onclick = play
$('compileRack').onclick = () => run('build')
$('uf2').onclick = () =>
  download(
    image,
    plan.performance
      ? (nativeUSB() ? 'RP2040-USB' : piZero() ? 'RP2040-PiZero' : 'WS34641') + '-Performance.uf2'
      : plan.target + '-rack-test.uf2',
  )
$('rack').onclick = () => download(plan.rack, 'rack.yaml')
$('project').onclick = () => download(plan.project, 'firmware.yaml')
$('openFW').onclick = () => sendDesign(plan.project || plan.rack, 'designer-rack', missed)
show(imported ? 1 : 0)
