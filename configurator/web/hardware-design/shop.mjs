import { builds, boards } from './bench.mjs'
import { estimate, money } from './build-cost.mjs'
import { illustration } from './shop-art.mjs'

const $ = (id) => document.getElementById(id)
const node = (tag, message, cls) => {
  const n = document.createElement(tag)
  if (message) n.textContent = message
  if (cls) n.className = cls
  return n
}
const groups = [
  [
    'Music',
    {
      synth: 'Synth',
      seq: 'Sequencer',
      bridge: 'MIDI bridge',
      monitor: 'MIDI processing',
      effects: 'Effects',
      arp: 'Arpeggiator',
    },
  ],
  [
    'Assembly',
    {
      sides: 'Zero · side pins only',
      cable: 'No patch wires',
      tdm: 'Two processors · TDM',
      mcu: 'Microcontroller',
      os: 'Linux',
    },
  ],
  ['Board · match any', boards],
  [
    'Audio',
    {
      line: 'I²S line output',
      speaker: 'Speaker amp',
      usb: 'USB audio',
      mic: 'Microphone',
      stereo: 'Stereo microphones',
    },
  ],
  [
    'Connections',
    { pc: 'Computer USB', pair: 'Computer bridge', host: 'USB host', hub: 'USB hub', card: 'microSD' },
  ],
  [
    'Controls & displays',
    { keys: 'Buttons', dial: 'Encoder', oled: 'OLED', hat: 'LCD HAT', apc: 'APC controller' },
  ],
]
const boardKey = (k) => Object.hasOwn(boards, k)
const labels = Object.assign({}, ...groups.map((g) => g[1]))
// Keep the Linux platform filter distinct from the original Pi Zero's board code.
const page = new URL(location.href)
const offline = page.protocol === 'file:'
const selected = new Set(page.searchParams.getAll('f').filter((k) => Object.hasOwn(labels, k)))
const fields = ['search', 'low', 'high', 'sort', 'base', 'cost']
const normalize = (t) => t.toLowerCase().replaceAll('²', '2').replace(/[-–]/g, '')
const entries = builds.map((b) => {
  const flags = new Set([...b.features, ...b.fit, b.board, b.linux ? 'os' : 'mcu'])
  if (b.board === 'zero') flags.add('sides')
  if (
    b.number === '03' ||
    (b.number > '30' && !b.fit.some((k) => ['line', 'keys', 'dial', 'oled'].includes(k)))
  )
    flags.add('cable')
  if (flags.has('key')) flags.add('keys')
  if (b.number === '27') flags.add('pair')
  if (b.music.midi.includes('arp')) flags.add('arp')
  if (b.music.effects.length) flags.add('effects')
  if (b.music.surfaces.some((t) => t.startsWith('apc'))) flags.add('apc')
  if (b.number === '17') flags.add('hub')
  const tags = Object.keys(labels).filter(
    (k) =>
      flags.has(k) &&
      !boardKey(k) &&
      !['mcu', 'os', 'sides'].includes(k) &&
      !(k === 'mic' && flags.has('stereo')),
  )
  const quote = estimate(b)
  const haystack = normalize(
    [
      b.number,
      b.name,
      boards[b.board],
      b.trial,
      ...tags.map((k) => labels[k]),
      ...quote.lines.map((p) => p.name),
      ...Object.values(b.music).flat(),
    ].join(' '),
  )
  return { b, flags, tags, quote, haystack, image: illustration(b) }
})
const controls = new Map()
function card({ b, tags, quote, image }, basis, base) {
  const item = node('div', '', 'product')
  const link = node('a', '', 'photo')
  const sides = selected.has('sides')
  const params = new URLSearchParams({ build: b.number, base })
  if (sides) params.set('pins', 'sides')
  link.href = offline
    ? b.number + (sides ? '/sides/' : '/') + base + '.svg'
    : 'bench.html?' + params + '#detail'
  link.setAttribute('aria-label', 'Open ' + b.name)
  link.dataset.board = b.board
  link.innerHTML = image
  link.append(node('b', b.number))
  const title = node('a', b.name)
  title.href = link.href
  const h = node('h2')
  h.append(title)
  const features = node('div', '', 'tags')
  features.append(...tags.map((k) => node('span', labels[k])))
  const body = node('div', '', 'body')
  body.append(
    node('div', boards[b.board] + (b.fit.includes('peer') ? ' + YD-RP2040' : ''), 'model'),
    h,
    features,
  )
  const cost = node('div', '', 'price')
  cost.append(
    node('strong', money(quote[basis])),
    node('span', basis === 'board' ? 'main board' : 'parts subtotal'),
  )
  const bottom = node('div', '', 'bottom')
  const extra = node('span', quote.extra.length ? 'Extra · ' + quote.extra.join(', ') : '', 'extra')
  const actions = node('div', '', 'buttons')
  const wiring = node('a', base === 'breadboard' ? 'Breadboard →' : 'Perfboard →')
  wiring.href = link.href
  const wizard = node('a', 'Wizard')
  params.delete('build')
  params.set('bench', b.number)
  wizard.href =
    (offline ? 'https://ai.dweomyr.it/minimidi/configurator/hardware-design/' : '') +
    'wizard.html?' +
    params
  actions.append(wiring, wizard)
  bottom.append(cost, extra, actions)
  body.append(bottom)
  item.append(link, body)
  return item
}
function action(parent, label, fn) {
  const button = node('button', label)
  button.onclick = () => {
    fn()
    refresh()
  }
  parent.append(button)
}
function clear() {
  selected.clear()
  $('search').value = $('low').value = $('high').value = ''
}
function refresh() {
  const basis = $('cost').value
  const words = normalize($('search').value.trim()).split(/\s+/)
  const [low, high] = ['low', 'high'].map((id) => $(id).value)
  const pool = entries.filter(
    (e) =>
      words.every((w) => e.haystack.includes(w)) &&
      (!low || e.quote[basis] >= Math.round(+low * 100)) &&
      (!high || e.quote[basis] <= Math.round(+high * 100)),
  )
  const boardsWanted = [...selected].filter(boardKey)
  const wants = [...selected].filter((k) => !boardKey(k))
  const possible = pool.filter((e) => wants.every((k) => e.flags.has(k)))
  const visible = possible.filter((e) => !boardsWanted.length || boardsWanted.includes(e.b.board))
  for (const [k, { input, count }] of controls) {
    const n = (boardKey(k) ? possible : visible).filter((e) => e.flags.has(k)).length
    input.checked = selected.has(k)
    input.disabled = !n && !input.checked
    count.textContent = n
  }
  const chips = $('chips')
  chips.replaceChildren()
  for (const k of selected) action(chips, labels[k] + ' ×', () => selected.delete(k))
  for (const [id, title] of [
    ['low', 'Min $'],
    ['high', 'Max $'],
    ['search', ''],
  ])
    if ($(id).value) action(chips, title + $(id).value + ' ×', () => ($(id).value = ''))
  $('badge').textContent = chips.childElementCount || ''
  if (chips.childElementCount) action(chips, 'Clear all', clear)
  $('found').textContent = visible.length + ' of ' + entries.length + ' builds'
  $('apply').textContent = 'Show ' + visible.length + ' builds'
  $('scope').textContent =
    (basis === 'board'
      ? 'USD for the main board alone.'
      : 'USD subtotals include priced boards and modules.') +
    ' Excludes mounting, cables, power, taxes and listed extras. Illustrations are schematic. ' +
    (offline
      ? 'Prices and links are in prices.csv. The wizard needs internet access.'
      : 'Open a build for sources.')
  const by = {
    cheap: (a, b) => a.quote[basis] - b.quote[basis],
    dear: (a, b) => b.quote[basis] - a.quote[basis],
    few: (a, b) => a.b.fit.length - b.b.fit.length,
    name: (a, b) => a.b.name.localeCompare(b.b.name),
  }
  if (by[$('sort').value]) visible.sort(by[$('sort').value])
  $('grid').replaceChildren(...visible.map((e) => card(e, basis, $('base').value)))
  if (!visible.length) {
    const empty = node('div')
    empty.append(
      node('h2', +low > +high && high ? 'Minimum exceeds maximum' : 'No matching builds'),
      node('p', 'Remove a filter or widen the price range.'),
    )
    action(empty, 'Clear all filters', clear)
    $('grid').append(empty)
  }
  const url = new URL(location.href)
  url.search = ''
  for (const k of selected) url.searchParams.append('f', k)
  for (const id of fields) {
    const el = $(id)
    if (el.value && el.selectedIndex !== 0) url.searchParams.set(id, el.value)
  }
  if (!offline) history.replaceState(null, '', url)
}
for (const [name, opts] of groups) {
  const section = node('details')
  section.open = true
  section.append(node('summary', name))
  for (const [k, v] of Object.entries(opts)) {
    const row = node('label'),
      input = node('input'),
      count = node('span')
    input.type = 'checkbox'
    input.value = k
    input.onchange = () => {
      if (input.checked) selected.add(k)
      else selected.delete(k)
      refresh()
    }
    controls.set(k, { input, count })
    row.append(input, node('span', v), count)
    section.append(row)
  }
  $('facets').append(section)
}
for (const id of fields) {
  const el = $(id)
  const value = page.searchParams.get(id)
  if (value !== null) {
    el.value = value
    if (el.selectedIndex === -1) el.selectedIndex = 0
  }
  el.oninput = refresh
}
for (const budget of [10, 20, 40])
  action($('presets'), '≤ $' + budget, () => {
    $('low').value = ''
    $('high').value = budget
  })
const mobile = matchMedia('(max-width:760px)')
const collapse = () => {
  $('panel').open = !mobile.matches
}
mobile.onchange = collapse
collapse()
$('apply').onclick = () => {
  $('panel').open = false
  $('found').scrollIntoView({ block: 'center' })
}
refresh()
