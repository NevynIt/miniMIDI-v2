import { boards, builds, makeBench } from './bench.mjs'
import { drawing, landing, carrier } from './bench-drawing.mjs'
import { sendDesign } from './transfer.mjs'

const $ = (id) => document.getElementById(id)
const node = (tag, text, css) => {
  const e = document.createElement(tag)
  if (text) e.textContent = text
  if (css) e.className = css
  return e
}
function button(label, fn, sub) {
  const e = node('button', label)
  e.onclick = fn
  if (sub) e.append(node('span', sub))
  return e
}
function list(values) {
  const ul = node('ul')
  for (const v of values) ul.append(node('li', v))
  return ul
}
function save(blob, name) {
  const link = node('a')
  link.href = URL.createObjectURL(blob)
  link.download = name
  link.click()
  setTimeout(() => URL.revokeObjectURL(link.href), 30000)
}
const tags = {
  'USB audio': ['usb'],
  'LCD HAT': ['hat'],
  APC: ['apc'],
  'No jumpers': [],
  Keys: ['key', 'keys'],
  Encoder: ['dial'],
  OLED: ['oled'],
  Line: ['line'],
  Speaker: ['speaker'],
  Mic: ['mic', 'stereo'],
  Card: ['card'],
  'USB host': ['host'],
  TDM: ['peer'],
}
const selected = new Set()
let active,
  revision = 0
function pick(b) {
  const url = new URL(location.href)
  url.searchParams.set('build', b.number)
  url.hash = ''
  history.replaceState(null, '', url)
  show(b)
  $('detail').scrollIntoView({ block: 'start' })
}
function refresh() {
  for (const [i, k] of Object.keys(tags).entries())
    $('filters').children[i].setAttribute('aria-pressed', selected.has(k))
  const group = $('collection').value
  const filterURL = new URL(location.href)
  if (group) filterURL.searchParams.set('collection', group)
  else filterURL.searchParams.delete('collection')
  history.replaceState(null, '', filterURL)
  const options = builds.filter(
    (b) =>
      (!group ||
        (group === 'future'
          ? b.candidate
          : group === 'owned'
            ? !b.candidate
            : group === 'new'
              ? b.number > '30'
              : b.number <= '30')) &&
      (!$('chip').value || $('chip').value === b.board) &&
      [...selected].every((t) =>
        t === 'No jumpers'
          ? b.number === '03' ||
            (b.number > '30' && !b.fit.some((x) => ['line', 'keys', 'dial', 'oled'].includes(x)))
          : tags[t].some((k) => b.fit.includes(k)),
      ),
  )
  $('count').textContent = options.length + ' of ' + builds.length + ' builds'
  $('list').replaceChildren()
  $('jump').replaceChildren(...options.map((b) => new Option(b.number + ' · ' + b.name, b.number)))
  let level
  for (const b of options) {
    if (level !== b.level) $('list').append(node('small', (level = b.level)))
    const e = button(
      b.number + '   ' + b.name,
      () => pick(b),
      boards[b.board] + (b.fit.includes('peer') ? ' + YD' : ''),
    )
    e.dataset.build = b.number
    $('list').append(e)
  }
  show(options.includes(active) ? active : options[0])
}
async function show(b) {
  const request = ++revision
  active = b
  for (const e of document.querySelectorAll('[data-build]'))
    e.setAttribute('aria-pressed', e.dataset.build === b?.number)
  const box = $('detail')
  if (!b) {
    box.replaceChildren(
      node('h2', 'No matching build'),
      node('p', 'Clear a filter or select another board.'),
    )
    return
  }
  $('jump').value = b.number
  const url = new URL(location.href)
  url.searchParams.set('build', b.number)
  history.replaceState(null, '', url)
  box.replaceChildren(
    node('small', b.level + '  /  ' + boards[b.board]),
    node('h2', b.number + ' · ' + b.name),
    node('p', b.trial),
  )
  try {
    const { design, file } = await makeBench(b)
    if (active !== b || request !== revision) return
    const { wires, notes, bom, scope } = design.extensions.bench
    const actions = node('div', '', 'act')
    const go = node('a', 'Use in wizard →')
    go.href = 'wizard.html?bench=' + b.number
    const svg = drawing(b, wires)
    const prefix = 'miniMIDI-' + b.number
    const download = (s, suffix) =>
      save(new Blob([s], { type: 'image/svg+xml' }), prefix + suffix + '.svg')
    const edit = button('Hardware Designer ↗', () =>
      sendDesign(file, 'guide-design', () =>
        box.prepend(node('p', 'Allow a new tab or save and open the hardware YAML.')),
      ),
    )
    edit.id = 'review'
    actions.append(
      go,
      edit,
      button('Hardware YAML ↓', () => save(file, prefix + '.yaml')),
      button('Wiring SVG ↓', () => download(svg, '-wires')),
    )
    const board = carrier(b, wires)
    if (board) actions.append(button('Carrier SVG ↓', () => download(board.image, '-carrier')))
    const plan = landing(b, wires)
    if (plan) actions.append(button('Layout SVG ↓', () => download(plan.image, '-layout')))
    box.append(
      actions,
      node('p', scope, 'note'),
      node('h3', 'Gather these parts'),
      node('p', bom.join('  ·  ')),
      node('h3', 'Assembly and first check'),
      list(notes),
    )
    if (plan) {
      box.append(
        node('h3', 'Perfboard with a socketed Zero'),
        node(
          'p',
          'Use a fresh module with downward headers on all three edges. Put individual cables on the labelled output pins. Check each pair and isolation to its neighbours with power off.',
        ),
      )
      box.insertAdjacentHTML('beforeend', board.image)
      box.append(node('h3', 'Breadboard without soldering'), node('p', plan.note))
      box.insertAdjacentHTML('beforeend', plan.image)
      box.append(
        node('p', plan.list.map((r) => r.pair + '  ' + r.from + ' / ' + r.to).join('   ·   '), 'note'),
      )
    }
    box.append(node('h3', 'Connection map'))
    if (b.number > '30')
      box.append(
        node(
          'p',
          'Onboard traces and seated HAT contacts are shown for reference. Do not duplicate them with jumper wires.',
          'note',
        ),
      )
    box.insertAdjacentHTML('beforeend', svg)
    if (wires.length) {
      const details = node('details')
      const summary = node('summary')
      const update = () =>
        (summary.textContent =
          'Wire checklist  ·  ' + details.querySelectorAll(':checked').length + ' / ' + wires.length)
      details.append(summary)
      for (const [i, w] of wires.entries()) {
        const label = node('label', '', 'check'),
          input = node('input')
        input.type = 'checkbox'
        input.onchange = update
        label.append(input, i + 1 + '   ' + w.from + '  /  ' + w.to)
        details.append(label)
      }
      update()
      details.open = true
      box.append(details)
    }
    box.append(button('Print this build', () => window.print()))
  } catch (e) {
    if (active === b) box.append(node('p', e.message))
  }
}
for (const [k, v] of Object.entries(boards)) $('chip').add(new Option(v, k))
$('chip').onchange = refresh
$('jump').onchange = () => pick(builds.find((b) => b.number === $('jump').value))
for (const k of Object.keys(tags))
  $('filters').append(
    button(k, () => {
      if (selected.has(k)) selected.delete(k)
      else selected.add(k)
      refresh()
    }),
  )
function reset() {
  selected.clear()
  $('chip').value = ''
  $('collection').value = ''
  refresh()
}
$('filters').append(button('Clear', reset))
for (const [i, n] of ['01', '02', '19'].entries()) {
  const b = builds.find((b) => b.number === n)
  const e = button(
    b.name,
    () => {
      active = b
      reset()
      $('detail').scrollIntoView({ block: 'start' })
    },
    ['01   /   Zero + two buttons', '02   /   Zero + stereo DAC', '19   /   Combine both builds'][i],
  )
  e.dataset.build = n
  $('starters').append(e)
}
$('total').textContent = builds.length
$('collection').onchange = refresh
for (const n of ['31', '35', '39', '43', '47']) {
  const b = builds.find((b) => b.number === n)
  const choice = button(
    boards[b.board],
    () => {
      selected.clear()
      $('collection').value = ''
      $('chip').value = b.board
      active = b
      refresh()
      $('detail').scrollIntoView({ block: 'start' })
    },
    n + '–' + (Number(n) + 3) + (b.candidate ? ' · Considering' : ' · On hand'),
  )
  $('families').append(choice)
}
const query = new URLSearchParams(location.search)
active = builds.find((b) => b.number === query.get('build'))
if (['new', 'owned', 'future', 'original'].includes(query.get('collection')))
  $('collection').value = query.get('collection')
refresh()
