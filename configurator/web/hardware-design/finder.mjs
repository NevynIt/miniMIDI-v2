import {
  pairType,
  groups,
  items,
  kit,
  coverage,
  missing,
  labels,
  references,
  reviewed,
  modules,
} from './match.mjs'
import { makeDesign, problem } from './design.mjs'

const $ = (s) => document.querySelector(s)
function node(tag, text, className) {
  const el = document.createElement(tag)
  if (text) el.textContent = text
  if (className) el.className = className
  return el
}
function button(label, fn) {
  const b = node('button', label)
  b.onclick = fn
  return b
}
const cards = [...$('.cards').children]
const chips = new Map()
const list = (keys) => keys.map((k) => labels[k]).join(' · ')
const usd = (cents) => '$' + (cents / 100).toFixed(2)
const mount = $('#mount')
const demos = {
  hat: [['screen', 'stick', 'host', 'sd'], 'hat'],
  strip: [['strip', 'pc'], 'strip'],
  duo: [['duo'], 'duo'],
  bank: [['bank', 'pc'], 'z2350M', 10],
  motion: [['motion', 'touch'], 'round'],
  tdm: [['tdm'], 'wired'],
}
let rows = [],
  wants = [],
  snapshot,
  revision = 0
for (const [name, options] of Object.entries(groups)) {
  const group = node('div'),
    choices = node('div', '', 'options')
  group.append(node('small', name), choices)
  for (const [key, label] of Object.entries(options)) {
    const chip = button(label, () => {
      wants = wants.includes(key) ? wants.filter((k) => k !== key) : [...wants, key]
      refresh()
    })
    chip.dataset.key = key
    choices.append(chip)
    chips.set(key, chip)
  }
  $('.facets').append(group)
}
function select(next) {
  rows = next
  refresh()
  $('#build').scrollIntoView({ block: 'start' })
}
function setDemo(name) {
  const [goals, code, qty = 1] = demos[name]
  clearFilters()
  wants = goals
  mount.selectedIndex = name === 'bank' ? 1 : 0
  select([{ code, qty }])
}
for (const b of document.querySelectorAll('[data-demo]')) b.onclick = () => setDemo(b.dataset.demo)
function clearFilters() {
  $('#query').value = ''
  $('#use').selectedIndex = $('#order').selectedIndex = 0
  wants = []
}
$('#reset').onclick = () => {
  clearFilters()
  refresh()
}
for (const card of cards) {
  const code = card.dataset.code,
    item = items.get(code)
  const foot = node('div', '', 'foot')
  const tag =
    reviewed[code] ??
    (references[code] || ['pico', 'pico2'].includes(code) ? 'Designer reference' : 'Research candidate')
  const add = button('Add', () =>
    select(
      rows.some((r) => r.code === code) ? rows.filter((r) => r.code !== code) : [...rows, kit(code)],
    ),
  )
  add.setAttribute('aria-label', 'Add ' + item.name)
  foot.append(node('span', tag), add)
  card.append(node('div', list(item.features), 'tags'), foot)
  card.dataset.search = [item.name, item.note, list([...coverage([kit(code)]).features]), tag]
    .join(' ')
    .toLowerCase()
}
function filter() {
  const term = $('#query').value.trim().toLowerCase(),
    use = $('#use').value
  const candidates = cards.filter(
    (c) => (use === 'All' || c.dataset.use === use) && c.dataset.search.includes(term),
  )
  const price = (c) => Number(c.dataset.usd) || Infinity
  if ($('#order').selectedIndex) candidates.sort((a, b) => price(a) - price(b))
  const singles = candidates.filter((c) => !missing([kit(c.dataset.code)], wants).length)
  const pairs = []
  if (wants.length) {
    for (const [i, left] of candidates.entries()) {
      if (singles.includes(left)) continue
      for (const right of candidates.slice(i)) {
        if (singles.includes(right) || left.dataset.code === 'duo' || right.dataset.code === 'duo')
          continue
        const a = left.dataset.code,
          b = right.dataset.code
        const next = a === b ? [{ code: a, qty: 2 }] : [kit(a), kit(b)]
        if (!problem(next) && !missing(next, wants).length) pairs.push(next)
      }
    }
  }
  const target = $('#pairs')
  target.replaceChildren()
  const score = (rs) => {
    const c = coverage(rs)
    return (c.unpriced ? 1e6 : 0) + c.total
  }
  pairs.sort((a, b) => score(a) - score(b))
  if (pairs.length) {
    target.append(node('b', 'Pair ideas · check the connections before building'), node('br'))
    for (const next of pairs.slice(0, 4)) {
      const c = coverage(next)
      const name = next.map((r) => (r.qty === 2 ? '2 × ' : '') + items.get(r.code).name).join(' + ')
      target.append(button(name + (c.unpriced ? '' : ' · ' + usd(c.total)), () => select(next)))
    }
  }
  if (pairs.length > 4) {
    const more = button('Show all ' + pairs.length + ' pairs', () => {
      const list = node('select')
      list.setAttribute('aria-label', 'All matching pairs')
      for (const [i, next] of pairs.entries()) {
        const c = coverage(next)
        list.add(
          new Option(
            next.map((r) => (r.qty === 2 ? '2 × ' : '') + items.get(r.code).name).join(' + ') +
              (c.unpriced ? '' : ' · ' + usd(c.total)),
            i,
          ),
        )
      }
      more.replaceWith(
        list,
        button('Use pair', () => select(pairs[list.selectedIndex])),
      )
      list.focus()
    })
    target.append(more)
  }
  let visible = singles
  if (!singles.length && wants.length && candidates.length) {
    const rank = (c) => missing([kit(c.dataset.code)], wants).length
    const best = Math.min(...candidates.map(rank))
    visible = candidates.filter((c) => rank(c) === best && best < wants.length)
    target.append(
      node(
        'p',
        visible.length
          ? 'Closest individual options below. Each lists the missing features.'
          : 'No individual matches. Remove a feature or reset filters.',
        'warning',
      ),
    )
  }
  if (!candidates.length)
    target.append(node('p', 'No results. Try a different name or reset filters.', 'warning'))
  for (const card of visible) {
    const code = card.dataset.code,
      selected = rows.some((r) => r.code === code)
    card.classList.toggle('selected', selected)
    const b = card.querySelector('button')
    b.textContent = selected ? 'Remove' : rows.length ? 'Add second' : 'Add to build'
    b.disabled =
      !selected &&
      (rows.length === 2 || rows.some((r) => references[r.code]) || !!(rows.length && references[code]))
    if (b.disabled) b.textContent = 'Clear build first'
    b.setAttribute('aria-label', b.textContent + ' ' + items.get(code).name)
    const gaps = missing([kit(code)], wants)
    card.querySelector('.tags').textContent = gaps.length
      ? 'Missing · ' + list(gaps)
      : list(items.get(code).features)
  }
  $('.cards').replaceChildren(...visible)
  $('output').textContent =
    singles.length +
    ' of ' +
    cards.length +
    ' options' +
    (pairs.length ? ' · ' + pairs.length + ' pairs' : '')
}
$('.controls').oninput = filter
function parts() {
  const root = $('#parts')
  root.replaceChildren()
  const c = coverage(rows)
  $('#subtotal').textContent = rows.length
    ? [
        c.cpus + ' processor' + (c.cpus === 1 ? '' : 's'),
        c.total ? usd(c.total) : '',
        c.unpriced ? c.unpriced + ' unpriced' : '',
      ]
        .filter(Boolean)
        .join(' · ')
    : ''
  for (const row of rows) {
    const item = items.get(row.code),
      line = node('div', '', 'line')
    line.append(
      node('strong', (row.qty > 1 && !modules.includes(row.code) ? row.qty + ' × ' : '') + item.name),
    )
    if (modules.includes(row.code)) {
      const qty = node('select')
      for (let i = 1; i <= 10; i++) qty.add(new Option(i, i))
      qty.value = row.qty
      qty.onchange = () => {
        row.qty = Number(qty.value)
        refresh()
      }
      const label = node('label', 'Quantity')
      label.append(qty)
      line.append(label)
    }
    if (item.price !== null) line.append(node('span', usd(Math.round(item.price * 100) * row.qty)))
    line.append(button('Remove', () => select(rows.filter((other) => other !== row))))
    root.append(line)
  }
  $('#mounting').hidden = !rows.length
  $('#method').textContent = [
    'Check each module and the cables between them.',
    'Use sockets or headers and leave each USB plug accessible.',
    'Verify the footprints, underside clearance and power paths before layout.',
  ][mount.selectedIndex]
  if (
    rows.length === 2 &&
    !rows.some((r) => r.code === 'flex') &&
    pairType(rows) !== 'r9' &&
    rows[0].code !== rows[1].code
  )
    root.append(button('Swap primary board', () => select([...rows].reverse())))
  const gaps = missing(rows, wants)
  $('#advice').replaceChildren()
  if (rows.some((r) => r.code === 'flex') && rows.length === 1) {
    for (const code of ['xiao', 'zero', 'z2350'])
      root.append(button('Add ' + items.get(code).name, () => select([kit(code), kit('flex')])))
  }
  if (rows.length) {
    if (gaps.length) $('#advice').append(node('p', 'Still missing · ' + list(gaps), 'warning'))
    else if (wants.length) $('#advice').append(node('p', 'Candidate for ' + list(wants)))
    for (const row of rows) $('#advice').append(node('p', items.get(row.code).note))
  }
}
function drawPins(d, h) {
  const details = node('details'),
    scroll = node('div', '', 'scroll'),
    table = node('table')
  details.id = 'pinMap'
  const headers = node('tr')
  for (const val of ['Processor', 'Port / part', 'Signals or route']) headers.append(node('th', val))
  table.append(headers)
  const row = (...values) => {
    const tr = node('tr')
    for (const val of values) tr.append(node('td', val))
    table.append(tr)
  }
  const signals = (p) =>
    Object.entries(p)
      .map(([k, v]) => k.toUpperCase() + ' ' + v)
      .join(' · ')
  for (const cpu of h.processors) {
    const p = h.profiles.find((p) => p.id === d.components.find((c) => c.id === cpu.host)?.profile)
    row(cpu.id, p.name, cpu.platform + ' · ' + cpu.gpio.length + ' GPIOs in profile')
    for (const mode of cpu.usb?.modes ?? [])
      for (const path of mode.paths)
        row(cpu.id, path.id, path.pins ? signals(path.pins) : 'Dedicated USB')
    for (const link of d.connections) {
      const bus = d.buses.find((b) => b.id === link.bus)
      const pins =
        bus.controller === cpu.id ? link.pins : link.component === cpu.id ? link.peerPins : null
      if (!pins) continue
      const part = d.components.find((c) => c.id === link.component)
      const profile = h.profiles.find((p) => p.id === part.profile)
      const port = profile.ports.find((p) => p.id === link.port)
      const addr = link.address ?? port?.address?.fixed
      row(
        cpu.id,
        profile.name + ' · ' + link.port,
        bus.type.toUpperCase() + (addr ? ' 0x' + addr.toString(16) : '') + ' · ' + signals(pins),
      )
    }
    if (!p.extensions?.xiao?.pinout && cpu.gpio.some((g) => g.state === 'available'))
      row(
        cpu.id,
        'Available in profile',
        cpu.gpio
          .filter((g) => g.state === 'available')
          .map((g) => g.pin)
          .join(' · '),
      )
    if (p.extensions?.xiao?.pinout) row(cpu.id, 'Header / pads', signals(p.extensions.xiao.pinout))
  }
  details.append(
    node('summary', 'GPIO & connections · ' + d.connections.length + ' peripheral / peer links'),
    scroll,
  )
  scroll.append(table)
  const links = new Set()
  for (const p of h.profiles)
    for (const url of p.source.split(' • '))
      if (url.startsWith('https://') && !links.has(url)) {
        links.add(url)
        const a = node('a', p.name)
        a.href = url
        a.rel = 'noreferrer'
        details.append(a, ' · ')
      }
  return details
}
async function prepare() {
  const id = ++revision
  snapshot = null
  for (const b of document.querySelectorAll('.exports button')) b.disabled = true
  $('#preview').replaceChildren()
  $('.exports').hidden = !rows.length
  $('#status').textContent = problem(rows) || 'Checking the hardware YAML…'
  if (problem(rows)) return
  try {
    const result = await makeDesign(structuredClone(rows), [...wants], mount.value)
    if (id !== revision) return
    snapshot = result
    const d = result.design,
      h = result.check.hardware,
      guide = d.extensions.boardGuide
    const preview = $('#preview')
    if (guide.transport) preview.append(node('p', guide.transport, 'warning'))
    if (guide.review.length) {
      const notes = node('ul')
      for (const note of guide.review) notes.append(node('li', note))
      preview.append(notes)
    }
    const main = h.processors.find((p) => p.id === d.primary)
    const supported = /^RP(2040|2350)/.test(main.platform)
    const partial = h.processors.filter((p) => !p.gpio.length)
    if (partial.length)
      preview.append(
        node(
          'p',
          'Inventory only · no GPIO map for ' +
            partial.map((p) => p.id + ' ' + p.platform).join(', ') +
            '.',
          'warning',
        ),
      )
    if (
      !supported &&
      rows.length === 2 &&
      rows.some(
        (r) => !['linux', 'linux2', 'nano', 'tab', 'esp', 'sense', 'teensy', 'flex'].includes(r.code),
      )
    )
      preview.append(node('p', 'Swap the primary to plan a local rack on the RP processor.'))
    if (h.review.length)
      preview.append(node('p', 'Designer checks · ' + h.review.join(' · '), 'warning'))
    preview.append(drawPins(d, h))
    $('#openHD').disabled = $('#saveYaml').disabled = false
    $('#openFW').disabled = !supported
    $('#status').textContent =
      main.id +
      ' · ' +
      main.platform +
      ' · ' +
      (supported
        ? 'Rack planning uses the primary CPU. Check board-specific firmware separately.'
        : 'Hardware Designer only. The firmware planner currently requires an RP2040 or RP2350 primary.')
  } catch (e) {
    if (id === revision) $('#status').textContent = 'Could not prepare the design. ' + e.message
  }
}
function refresh() {
  for (const [key, b] of chips) b.setAttribute('aria-pressed', String(wants.includes(key)))
  parts()
  filter()
  prepare()
}
mount.onchange = refresh
$('#saveYaml').onclick = () => {
  const link = node('a')
  link.href = URL.createObjectURL(snapshot.file)
  link.download =
    'miniMIDI-' + rows.map((r) => r.code + (r.qty > 1 ? '-' + r.qty : '')).join('-') + '.yaml'
  link.click()
  setTimeout(() => URL.revokeObjectURL(link.href), 30000)
}
function openDesigner(firmware) {
  const { file } = snapshot
  const destination = firmware
    ? new URL(
        location.port === '8115'
          ? location.origin.replace(/:8115$/, ':8103') + '/standard/planner.html?plan=build'
          : '/minimidi/apc-emulator/standard/planner.html?plan=build',
        location.origin,
      )
    : new URL('../', location.href)
  const token = crypto.getRandomValues(new Uint32Array(4)).join('-')
  destination.searchParams.set(firmware ? 'handoff' : 'guide', token)
  const child = window.open(destination)
  const fail = () => {
    if (snapshot?.file === file)
      $('#status').textContent = 'Could not reach the designer. Download the YAML and open it manually.'
  }
  if (!child) return fail()
  const timer = setTimeout(() => {
    window.removeEventListener('message', ready)
    fail()
  }, 60000)
  function ready(event) {
    if (
      event.source !== child ||
      event.origin !== destination.origin ||
      event.data?.kind !== (firmware ? 'designer-ready' : 'guide-ready') ||
      event.data.token !== token
    )
      return
    clearTimeout(timer)
    window.removeEventListener('message', ready)
    child.postMessage(
      { kind: firmware ? 'designer-hardware' : 'guide-design', token, file },
      destination.origin,
    )
  }
  window.addEventListener('message', ready)
}
$('#openHD').onclick = () => openDesigner(false)
$('#openFW').onclick = () => openDesigner(true)
$('#interactive').hidden = false
const start = new URLSearchParams(location.search).get('build')
if (Object.hasOwn(demos, start)) setDemo(start)
else refresh()
