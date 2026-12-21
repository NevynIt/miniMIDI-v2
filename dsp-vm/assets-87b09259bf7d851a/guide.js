import { Engine, moduleFor } from './engine.js'
import { hex, describeBytes } from './bytes.js'
import { instructions } from './opcodes.js'
import { lesson } from './lesson.js'
import { learn, listen } from './tutorial.js'
import { stepNotes } from './guide-audio.js'
import { initReference, showReference, operandLinks } from './language.js'

const $ = (id) => document.getElementById(id)
const search = $('search')
const initialProfile = new URLSearchParams(location.search).get('profile')
if (Array.from($('demoProfile').options).some((o) => o.value === initialProfile))
  $('demoProfile').value = initialProfile
const families = ['All', ...new Set(instructions.map((e) => e.family))]
let family = 'All',
  selected,
  engine,
  phaseBits,
  demo,
  stepped = false

function link(entry) {
  const a = document.createElement('a')
  a.href = '#op-' + entry.name
  a.dataset.family = entry.family
  a.textContent = entry.name.toUpperCase()
  return a
}
const tiles = instructions.map((entry, i) => {
  const tile = link(entry)
  const byte = document.createElement('small')
  byte.textContent = hex(i)
  tile.prepend(byte)
  tile.title = entry.effect
  tile.onclick = (event) => {
    if (location.hash === tile.hash && !event.ctrlKey && !event.metaKey) {
      event.preventDefault()
      showEntry(entry, true)
    }
  }
  $('tiles').append(tile)
  return tile
})
const buttons = families.map((name) => {
  const button = document.createElement('button')
  button.dataset.family = name
  button.textContent = name
  button.onclick = () => {
    family = name
    filter()
  }
  $('families').append(button)
  return button
})
function filter() {
  const query = search.value.toLowerCase().trim()
  const byByte = /^(0x[0-9a-f]{1,2}|[0-9][0-9a-f])$/.test(query)
  let count = 0
  instructions.forEach((op, i) => {
    const matches = byByte
      ? parseInt(query, 16) === i
      : [op.name, op.family, op.effect, op.args, op.note].some((text) => text.toLowerCase().includes(query))
    tiles[i].hidden = !matches || (family !== 'All' && family !== op.family)
    if (!tiles[i].hidden) count++
  })
  buttons.forEach((b) => b.setAttribute('aria-pressed', String(b.dataset.family === family)))
  $('count').textContent = count + ' / ' + tiles.length
  $('noMatch').hidden = count !== 0
}
function resetFilter() {
  family = 'All'
  search.value = ''
  filter()
}
$('clear').onclick = resetFilter
search.oninput = filter
search.onkeydown = (e) => {
  if (e.key === 'Enter') {
    e.preventDefault()
    const exact = instructions.findIndex((op) => op.name === search.value.trim().toLowerCase())
    const tile = tiles[exact]
    ;(tile && !tile.hidden ? tile : tiles.find((t) => !t.hidden))?.click()
  }
}
document.addEventListener('keydown', (e) => {
  if (e.key === '/' && !e.ctrlKey && !e.metaKey && !e.target.matches('input, textarea, select')) {
    e.preventDefault()
    if ($('opcodes').hidden) {
      location.hash = 'opcodes'
      route()
    }
    search.focus()
    search.select()
  }
})
function format(n) {
  return typeof n === 'number' && !Number.isInteger(n) ? String(+n.toPrecision(6)) : String(n)
}
function watch(result) {
  $('watch').replaceChildren()
  selected.watch.forEach((name, i) => {
    const row = document.createElement('div')
    const after = document.createElement('b')
    after.textContent = result ? format(result.after[i]) : '?'
    row.append(name + '   ' + format(demo.before[i]) + ' → ', after)
    $('watch').append(row)
  })
  stepped = !!result
  $('step').textContent = stepped ? '↶ Reset' : 'Step ' + selected.name.toUpperCase() + ' →'
  $('charge').textContent = (result?.work ?? selected.cost) + ' work'
}
function report(error) {
  $('step').disabled = true
  $('error').hidden = false
  $('error').textContent = 'Example unavailable. ' + error.message
}
function prepare() {
  if (!engine) return
  try {
    demo = lesson(engine, selected, phaseBits)
    if (demo.bytes[0] !== instructions.indexOf(selected))
      throw Error('Opcode guide and engine versions differ.')
    $('snippet').replaceChildren()
    demo.source.forEach((text, i) => {
      const row = document.createElement('span')
      if (i + 1 === demo.line) row.className = 'focusLine'
      row.textContent = text
      $('snippet').append(row)
    })
    describeBytes($('fields'), demo.bytes, demo.instruction)
    watch()
    $('step').disabled = $('copy').disabled = false
    $('copy').textContent = 'Copy code'
    $('error').hidden = true
  } catch (e) {
    report(e)
  }
}
$('step').onclick = () => {
  try {
    if (stepped) prepare()
    else watch(demo.step())
  } catch (e) {
    report(e)
  }
}
$('copy').onclick = async () => {
  try {
    await navigator.clipboard.writeText(demo.source.join('\n') + '\n')
    $('copy').textContent = 'Copied'
  } catch {
    const range = document.createRange()
    range.selectNodeContents($('snippet'))
    const selection = getSelection()
    selection.removeAllRanges()
    selection.addRange(range)
    $('copy').textContent = 'Ctrl/⌘ C'
  }
}
async function load() {
  const profile = $('demoProfile').value
  engine = null
  $('step').disabled = $('copy').disabled = true
  try {
    const module = await moduleFor(profile)
    if (profile !== $('demoProfile').value) return
    engine = new Engine(module)
    phaseBits = engine.build('block:\nret', 48000).binary[5]
    prepare()
    // Keep the user's PC, register watch and Step / Reset state intact.
    listen('hearStep', 'Hear step', () => stepNotes(lesson(new Engine(module), selected, phaseBits)))
  } catch (e) {
    report(e)
  }
}
$('demoProfile').onchange = load
function showEntry(entry, scroll) {
  const index = instructions.indexOf(entry)
  if (tiles[index].hidden) resetFilter()
  selected = entry
  tiles.forEach((tile, i) => tile.setAttribute('aria-current', String(i === index)))
  $('byte').textContent = '0x' + hex(index)
  $('mnemonic').textContent = entry.name.toUpperCase()
  $('syntax').replaceChildren(...operandLinks(entry))
  $('detail').dataset.family = entry.family
  $('category').textContent = entry.family
  $('charge').textContent = entry.cost + ' work'
  $('effect').textContent = entry.effect
  $('note').textContent = entry.note
  $('related').replaceChildren(
    'Related',
    ...entry.related.map((name) => link(instructions.find((e) => e.name === name))),
  )
  if (entry.name === 'native') {
    const lesson = document.createElement('a')
    lesson.href = '#native'
    lesson.textContent = 'Hear Prism →'
    $('related').append(lesson)
  }
  document.title = entry.name.toUpperCase() + ' · DSP Lab guide'
  prepare()
  if (scroll) {
    const target = matchMedia('(max-width: 990px)').matches ? $('detail') : $('opcodes')
    target.scrollIntoView({ block: 'start' })
  }
}
async function route() {
  const hash = location.hash
  const entry = instructions.find((e) => '#op-' + e.name === hash)
  const destination = showReference(hash.slice(1)) ?? $(hash.slice(1))
  const chapter = destination?.closest('main > section') ?? $('opcodes')
  for (const section of document.querySelectorAll('main > section')) section.hidden = section !== chapter
  for (const a of document.querySelectorAll('nav a')) {
    if (a.hash === '#' + chapter.id) a.setAttribute('aria-current', 'page')
    else a.removeAttribute('aria-current')
  }
  if (entry || !selected) showEntry(entry ?? instructions.find((e) => e.name === 'next'), !!entry)
  const lesson = learn(chapter.id)
  if (!entry) {
    document.title = document.querySelector('nav [aria-current]').textContent + ' · DSP Lab guide'
    if (destination && destination !== chapter) {
      if (destination.tagName === 'DETAILS') destination.open = true
      // The annotated listings above the anchor change height while loading.
      await lesson
      if (location.hash === hash) destination.scrollIntoView({ block: 'start' })
    } else window.scrollTo(0, 0)
  }
}
initReference()
window.addEventListener('hashchange', route)
filter()
route()
load()
