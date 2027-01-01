import { boardPicker, readSelection, selectBoard, boardSuffix } from './board-options.mjs'
import { boards, referenceBoards, builds, makeBench } from './bench.mjs'
import { estimate, money, limits } from './build-cost.mjs'
import { assembly, drawing, landing, carrier } from './bench-drawing.mjs'
import { illustration, musicCover, partIcon } from './shop-art.mjs'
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
function buildPictures(b) {
  const strip = node('div', '', 'pictures')
  for (const name of ['Cover art', 'Components']) {
    const image = node('span', '', 'visual')
    if (name === 'Cover art') image.append(musicCover(b))
    else image.innerHTML = illustration(b)
    const open = button('', () => {
      const dialog = $('picture-dialog')
      $('picture-name').textContent = b.name + ' · ' + name
      $('picture-frame').replaceChildren(image.cloneNode(true))
      dialog.showModal()
    })
    open.append(image, node('span', name, 'picture-label'))
    open.setAttribute('aria-label', 'Enlarge ' + name.toLowerCase() + ' for ' + b.name)
    open.setAttribute('aria-haspopup', 'dialog')
    strip.append(open)
  }
  return strip
}
$('picture-dialog').onclick = (e) => {
  if (e.target === $('picture-dialog')) e.target.close()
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
const query = new URLSearchParams(location.search)
let base = query.get('base') === 'perfboard' ? 'perfboard' : 'breadboard'
let sideChoice = query.get('pins') === 'sides'
const initial = readSelection(query.get('build'), query)
let chosen = initial.build?.board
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
        (group === 'linux'
          ? b.linux
          : group === 'mcu'
            ? !b.linux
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
async function show(reference, board = reference === active ? chosen : reference?.board) {
  const b = reference && selectBoard(reference, board)
  chosen = b?.board
  const request = ++revision
  active = reference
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
  const sides = sideChoice && b.board === 'zero'
  $('jump').value = b.number
  const url = new URL(location.href)
  url.searchParams.set('build', b.number)
  url.searchParams.set('base', base)
  if (b.reference) url.searchParams.set('board', b.board)
  else url.searchParams.delete('board')
  if (sides) url.searchParams.set('pins', 'sides')
  else url.searchParams.delete('pins')
  history.replaceState(null, '', url)
  box.replaceChildren(
    node('small', b.level + '  /  ' + boards[b.board]),
    node('h2', b.number + ' · ' + b.name),
    node('p', b.trial),
    buildPictures(b),
    boardPicker(reference, b, (key) => {
      show(reference, key)
      $('build-board').focus({ preventScroll: true })
    }),
  )
  try {
    if (initial.invalid && request === 1)
      box.append(
        node(
          'p',
          'The requested board or header combination has no matching pin map. Check the selection before wiring.',
          'note',
        ),
      )
    const mounts = node('div', '', 'act')
    for (const [k, v] of [
      ['breadboard', 'Breadboard'],
      ['perfboard', 'Perfboard'],
    ]) {
      const opt = button(v, () => {
        base = k
        show(reference)
      })
      opt.setAttribute('aria-pressed', base === k)
      mounts.append(opt)
    }
    if (b.board === 'zero') {
      const label = node('label', '', 'check')
      const mode = node('input')
      mode.type = 'checkbox'
      mode.checked = sides
      mode.id = 'sides'
      mode.onchange = () => {
        sideChoice = mode.checked
        show(reference)
      }
      label.append(mode, 'Side headers only · leave GP9–13 open')
      mounts.append(label)
    }
    box.append(mounts)
    const { design, file } = await makeBench(b, sides)
    if (active !== reference || request !== revision) return
    const { wires, notes, bom, scope } = design.extensions.bench
    const actions = node('div', '', 'act')
    const go = node('a', 'Use in wizard →')
    go.href = 'wizard.html?bench=' + b.number + '&base=' + base + boardSuffix(b, sides)
    const play = node('a', '▶ Play')
    play.href = go.href + '&play=1'
    const mount = assembly(b, wires, base, sides)
    const svg = drawing(b, wires)
    const prefix = 'miniMIDI-' + b.number + (b.reference ? '-' + b.board : '') + (sides ? '-sides' : '')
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
      play,
      edit,
      button('Hardware YAML ↓', () => save(file, prefix + '.yaml')),
      button('Mounting SVG ↓', () => download(mount.image, '-' + base)),
      button('Wiring SVG ↓', () => download(svg, '-wires')),
    )
    const carrierPlan = !sides && carrier(b, wires)
    if (carrierPlan)
      actions.append(button('Carrier SVG ↓', () => download(carrierPlan.image, '-carrier')))
    const plan = !sides && landing(b, wires)
    if (plan) actions.append(button('Layout SVG ↓', () => download(plan.image, '-layout')))
    const quote = estimate(b)
    const links = node('ul', '', 'part-prices')
    for (const part of quote.lines) {
      const row = node('li')
      const a = node('a', part.name)
      a.href = part.url
      a.rel = 'noreferrer'
      row.innerHTML = partIcon(part.icon)
      row.append(a, node('strong', money(part.cents)))
      links.append(row)
    }
    box.append(
      actions,
      node('h3', money(quote.total) + ' parts subtotal'),
      links,
      ...(quote.extra.length ? [node('p', 'Also budget for ' + quote.extra.join(', '))] : []),
      node('p', limits, 'note'),
      node('p', scope, 'note'),
      node('h3', 'Gather these parts'),
      node('p', bom.join('  ·  ')),
      node('h3', 'Assembly and first check'),
      list(notes),
    )
    box.append(node('h3', base === 'perfboard' ? 'Perfboard assembly' : 'Breadboard assembly'))
    box.insertAdjacentHTML('beforeend', mount.image)
    if (plan) {
      box.append(
        node('h3', 'Alternative · full socket carrier'),
        node(
          'p',
          'Use a fresh module with downward headers on all three edges. Put individual cables on the labelled output pins. Check each pair and isolation to its neighbours with power off.',
        ),
      )
      box.insertAdjacentHTML('beforeend', carrierPlan.image)
      box.append(node('h3', 'Alternative · patch leads'), node('p', plan.note))
      box.insertAdjacentHTML('beforeend', plan.image)
      box.append(
        node('p', plan.list.map((r) => r.pair + '  ' + r.from + ' / ' + r.to).join('   ·   '), 'note'),
      )
    }
    box.append(node('h3', 'Connection map'))
    if (wires.some((w) => w.to.includes('onboard') || w.to.startsWith('HAT ')))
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
    if (active === reference && request === revision) box.append(node('p', e.message))
  }
}
for (const [k, v] of Object.entries(referenceBoards)) $('chip').add(new Option(v, k))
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
      chosen = b.board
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
      chosen = b.board
      refresh()
      $('detail').scrollIntoView({ block: 'start' })
    },
    n + '–' + (Number(n) + 3),
  )
  $('families').append(choice)
}
active = initial.original
if (['new', 'mcu', 'linux', 'original'].includes(query.get('collection')))
  $('collection').value = query.get('collection')
refresh()
