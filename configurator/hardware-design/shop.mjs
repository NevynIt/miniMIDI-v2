import { boardPicker, selectBoard, buildFolder } from './board-options.mjs'
import { builds, referenceBoards, boards } from './bench.mjs'
import { estimate, money } from './build-cost.mjs'
import { illustration, musicCover } from './shop-art.mjs'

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
  ['Board · match any', referenceBoards],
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
const boardKey = (k) => Object.hasOwn(referenceBoards, k)
const labels = Object.assign({}, ...groups.map((g) => g[1]))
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
const choice = (key) => $(key).querySelector('input:checked').value
const modes = ['art', 'view']
for (const key of modes) {
  let pref = page.searchParams.get(key)
  if (!pref) {
    try {
      pref = localStorage.getItem('miniMIDI.shop.' + key)
    } catch {
      /* Optional storage */
    }
  }
  for (const input of $(key).querySelectorAll('input')) {
    if (input.value === pref) input.checked = true
    input.onchange = () => {
      try {
        localStorage.setItem('miniMIDI.shop.' + key, input.value)
      } catch {
        /* URL still works */
      }
      refresh()
    }
  }
}

function artwork(el, entry, mode = choice('art')) {
  el.dataset.board = entry.b.board
  if (mode === 'hardware') el.innerHTML = entry.image
  else el.replaceChildren(musicCover(entry.b))
}
let results = []
let index = 0
const viewer = $('viewer')
function display(at, board) {
  if (!results.length) return
  index = (at + results.length) % results.length
  const original = results[index]
  const b = selectBoard(original.b, board)
  const entry =
    b === original.b ? original : { ...original, b, quote: estimate(b), image: illustration(b) }
  const item = card(entry, $('cost').value, $('base').value)
  const title = item.querySelector('h2')
  title.id = 'preview-title'
  const note = node('p', entry.b.trial)
  const alternate = node('button', '', 'alternate')
  const main = item.querySelector('.photo')
  let mode = choice('art')
  function pair() {
    const other = mode === 'music' ? 'hardware' : 'music'
    alternate.setAttribute('aria-label', 'Enlarge ' + (other === 'music' ? 'cover art' : 'components'))
    artwork(alternate, entry, other)
  }
  pair()
  alternate.onclick = () => {
    mode = mode === 'music' ? 'hardware' : 'music'
    const number = main.querySelector('b')
    artwork(main, entry, mode)
    main.append(number)
    pair()
  }
  item.querySelector('.body').prepend(alternate)
  title.after(note)
  {
    const picker = boardPicker(original.b, b, (key) => {
      display(index, key)
      $('build-board').focus()
    })
    item.querySelector('.bottom').before(picker)
  }
  $('preview').replaceChildren(item)
  $('position').textContent = index + 1 + ' / ' + results.length
  $('prev').disabled = $('next').disabled = results.length < 2
  if (!viewer.open) viewer.showModal()
  if (!board) viewer.scrollTop = 0
}
$('prev').onclick = () => display(index - 1)
$('next').onclick = () => display(index + 1)
$('close').onclick = () => viewer.close()
viewer.onclose = () => $('preview').replaceChildren()
viewer.onkeydown = (e) => {
  if (e.target.tagName === 'SELECT') return
  if (e.key === 'ArrowLeft' || e.key === 'ArrowRight') {
    e.preventDefault()
    display(index + (e.key === 'ArrowLeft' ? -1 : 1))
  }
}
viewer.onclick = (e) => {
  if (e.target === viewer) viewer.close()
}
// The gallery shows the active grouping alongside the price.
function groupLabel({ b, tags, quote }) {
  const sound = b.music.sounds[0]?.split('.')[1]
  switch ($('sort').value) {
    case 'board':
      return boards[b.board]
    case 'goal':
      return labels[b.goals[0]]
    case 'sound':
      return sound ? sound[0].toUpperCase() + sound.slice(1) : 'No preset instrument'
    case 'rich':
      return tags.length + ' features'
    case 'few':
      return quote.extra.length + ' unpriced extras'
    default:
      return ''
  }
}
function tile(entry, at) {
  const button = node('button', '', 'tile product')
  const cover = node('div', '', 'photo')
  artwork(cover, entry)
  cover.append(node('b', entry.b.number))
  const caption = node('div', '', 'caption')
  const name = node('strong', entry.b.name)
  const summary = node('span', money(entry.quote[$('cost').value]))
  caption.append(name, summary)
  button.append(cover, caption)
  const group = groupLabel(entry)
  if (group) button.append(node('span', group, 'group-name'))
  button.setAttribute('aria-haspopup', 'dialog')
  button.onclick = () => display(at)
  return button
}
function card(entry, basis, base) {
  const { b, tags, quote } = entry
  const item = node('div', '', 'product')
  const link = node('a', '', 'photo')
  const sides = selected.has('sides') && b.board === 'zero'
  const params = new URLSearchParams({ build: b.number, base })
  if (sides) params.set('pins', 'sides')
  if (b.reference) params.set('board', b.board)
  link.href = offline ? buildFolder(b, sides) + base + '.svg' : 'bench.html?' + params + '#detail'
  link.setAttribute('aria-label', 'Open ' + b.name)
  artwork(link, entry)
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
  const play = node('a', '▶ Play')
  play.href = wizard.href + '&play=1'
  actions.append(wiring, play, wizard)
  bottom.append(cost, extra, actions)
  body.append(bottom)
  if ($('sort').value === 'sound') features.prepend(node('span', groupLabel(entry)))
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
    ' Excludes mounting, cables, power, taxes and listed extras. ' +
    (choice('art') === 'music'
      ? 'Cover art illustrates musical ideas. '
      : 'Illustrations are schematic. ') +
    (offline
      ? 'Prices and links are in prices.csv. The wizard needs internet access.'
      : 'Open a build for sources.')
  const alpha = (label) => (a, b) => label(a).localeCompare(label(b), 'en')
  const by = {
    board: alpha((e) => boards[e.b.board]),
    goal: alpha((e) => labels[e.b.goals[0]]),
    sound: alpha((e) => e.b.music.sounds[0] || 'zz'),
    rich: (a, b) => b.tags.length - a.tags.length,
    reverse: (a, b) => b.b.name.localeCompare(a.b.name, 'en'),
    cheap: (a, b) => a.quote[basis] - b.quote[basis],
    dear: (a, b) => b.quote[basis] - a.quote[basis],
    few: (a, b) => a.quote.extra.length - b.quote.extra.length,
    name: alpha((e) => e.b.name),
  }
  if (by[$('sort').value]) visible.sort(by[$('sort').value])
  results = visible
  const gallery = choice('view') === 'gallery'
  $('grid').classList.toggle('gallery', gallery)
  $('grid').replaceChildren(
    ...(gallery ? visible.map(tile) : visible.map((e) => card(e, basis, $('base').value))),
  )
  if (gallery) $('scope').textContent += ' Select an image for details.'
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
  for (const mode of modes) url.searchParams.set(mode, choice(mode))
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
