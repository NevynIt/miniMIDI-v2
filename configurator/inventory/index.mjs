import { computeWiring } from './compute-links.mjs'
import { boards } from './boards.mjs'

export async function loadBoard(id) {
  if (!Object.hasOwn(boards, id)) throw Error('Unknown miniMIDI board')
  const url = new URL(id + '.json', import.meta.url)
  let board
  if (url.protocol === 'file:' && globalThis.process?.versions?.node) {
    const { readFile } = await import('node:fs/promises')
    board = JSON.parse(await readFile(url, 'utf8'))
  } else {
    const response = await fetch(url)
    if (!response.ok) throw Error('Could not load ' + boards[id] + ' inventory.')
    board = await response.json()
  }
  if (id === 'compute') {
    board.sources.push(...computeWiring.sources)
    board.parts.push(...structuredClone(computeWiring.parts))
  }
  return board
}

function node(tag, text = '') {
  const el = document.createElement(tag)
  el.textContent = text
  return el
}

function fold(title, fill) {
  const box = node('details')
  box.append(node('summary', title))
  box.addEventListener('toggle', () => {
    if (box.open && box.childElementCount === 1) fill(box)
  })
  return box
}

function properties(values) {
  const list = node('dl')
  for (const [label, value] of Object.entries(values)) {
    if (value) list.append(node('dt', label), node('dd', value))
  }
  return list
}

function partView(part, trace) {
  const title = [part.ref, part.value || part.footprint, part.dnp && 'Do not fit']
    .filter(Boolean).join(' · ')
  return fold(title, box => {
    box.append(properties({
      Footprint: part.footprint || '—',
      Sheet: part.sheet, ...part.bom,
    }))
    if (part.pins.length) box.append(node('strong', 'Pad → net'))
    for (const [number, net] of part.pins) {
      const row = node('div', (number || 'Unnumbered') + ' → ')
      if (!net || /^unconnected-|^NC$/.test(net)) {
        row.append(net || 'No net assigned')
      } else {
        const button = node('button', net)
        button.type = 'button'
        button.addEventListener('click', () => trace(net))
        row.append(button)
      }
      box.append(row)
    }
  })
}

export function mountInventory(container) {
  const css = node('link')
  css.rel = 'stylesheet'
  css.href = new URL('inventory.css', import.meta.url).href
  const picker = node('select')
  for (const [id, name] of Object.entries(boards)) picker.add(new Option(name, id))
  const boardLabel = node('label', 'Board')
  boardLabel.append(picker)
  const query = node('input')
  query.type = 'search'
  query.placeholder = 'U1, BCLK, RP2350…'
  const search = node('label', 'Find a part or net on this board')
  search.append(query)
  const status = node('p')
  status.setAttribute('role', 'status')
  const parts = node('div')
  const tables = node('div')
  const trace = node('div')
  trace.tabIndex = -1
  const show = node('button', 'Show more parts')
  show.type = 'button'
  container.classList.add('board-inventory')
  container.replaceChildren(css, boardLabel, search, status, trace, tables, parts, show)
  let current, count, request = 0

  function traceNet(net) {
    trace.replaceChildren(node('strong', net + ' on ' + current.name))
    for (const part of current.parts) {
      const pads = part.pins.filter(([, wire]) => wire === net).map(([pad]) => pad)
      if (pads.length) trace.append(node('div', part.ref + ' · pad ' + pads.join(', ')))
    }
    const close = node('button', 'Close net')
    close.type = 'button'
    close.onclick = () => trace.replaceChildren()
    trace.append(close)
    trace.focus()
  }

  function render(more = false) {
    if (!current) return
    const term = query.value.toLowerCase().trim()
    const matches = current.parts.filter(p =>
      [p.ref, p.value, p.footprint, ...Object.values(p.bom || {}), ...p.pins.map(([, net]) => net)]
        .some(value => value.toLowerCase().includes(term)))
    if (!more) {
      trace.replaceChildren()
      parts.replaceChildren()
      count = 0
    }
    for (const part of matches.slice(count, count + 20)) {
      parts.append(partView(part, traceNet))
      count++
    }
    show.hidden = count >= matches.length
    status.textContent = matches.length
      ? count + ' of ' + matches.length + ' matching parts. Open a part and select a net to see the other pads on it.'
      : 'No matching parts on this board. Try a shorter name or clear the search.'
  }

  async function selectBoard() {
    const ticket = ++request
    current = undefined
    show.hidden = true
    query.value = ''
    status.textContent = 'Loading board…'
    for (const section of [parts, trace, tables]) section.replaceChildren()
    try {
      const data = await loadBoard(picker.value)
      if (ticket !== request) return
      current = data
      data.parts.sort((a,b) => a.ref.localeCompare(b.ref, 'en', {numeric: true}))
      tables.append(fold('Sources and limits', box => {
        box.append(node('p', 'These are board design records. A listed part may be optional. A net name describes intended wiring and does not establish continuity or electrical safety.'))
        for (const file of data.sources) box.append(node('div', 'hardware/' + data.folder + '/' + file))
      }))
      for (const [source, rows] of Object.entries(data.tables)) {
        tables.append(fold(source.split('/').pop().replaceAll('_', ' ').replace('.csv', ''), box => {
          for (const row of rows) box.append(properties(row))
        }))
      }
      render()
    } catch (error) {
      if (ticket === request) status.textContent = error.message
    }
  }
  picker.onchange = selectBoard
  query.oninput = () => render()
  show.onclick = () => render(true)
  selectBoard()
  return id => {
    if (!Object.hasOwn(boards, id)) return
    for (let n = container; n; n = n.parentElement)
      if (n.tagName === 'DETAILS') n.open = true
    picker.value = id
    picker.focus()
    return selectBoard()
  }
}
