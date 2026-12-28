import { shownMode } from '../model/usb.mjs'
import { usbControls } from './usb-panel.mjs'
import { makeGraph, labels, palette } from './graph.mjs'
import { draw } from './drawing.mjs'
import { netIndex } from '../model/hardware.mjs'

const $ = (id) => document.getElementById(id)
const text = (tag, s, cls = '') => {
  const n = document.createElement(tag)
  n.textContent = s
  n.className = cls
  return n
}
function menu(id, entries, selected) {
  const n = $(id)
  n.replaceChildren(...entries.map(([key, title]) => new Option(title, key)))
  if (entries.some(([key]) => key === selected)) n.value = selected
  return n.value
}
const includes = (row, q) => row.toLowerCase().includes(q.trim().toLowerCase())
const count = (n, label) =>
  n.toLocaleString('en') + ' ' + label + (n === 1 ? '' : 's')
const boardOptions = (h) =>
  h.positions.map((p) => [
    p.id,
    p.id + ' · ' + (h.boards[p.type]?.name ?? p.type),
  ])
function jump(panel) {
  $(panel).open = true
  $(panel).scrollIntoView({ block: 'start' })
}
function grid(root, headers, rows, empty) {
  const table = text('table', ''),
    head = table.createTHead().insertRow()
  for (const name of headers) head.append(text('th', name))
  const body = table.createTBody()
  for (const cells of rows) {
    const row = body.insertRow()
    for (const [index, value] of cells.entries()) {
      const cell = row.insertCell()
      cell.dataset.label = headers[index]
      if (typeof value === 'object') cell.append(value)
      else cell.textContent = value
    }
  }
  root.replaceChildren(rows.length ? table : text('p', empty))
}
function audit(h, show) {
  const cpus = h.processors
  const total = cpus.reduce((n, c) => n + c.gpio.length, 0)
  const parts = h.positions.reduce(
    (n, p) => n + Object.keys(h.boards[p.type]?.parts ?? {}).length,
    0,
  )
  const pads = h.positions.reduce(
    (n, p) =>
      n +
      Object.values(h.boards[p.type]?.parts ?? {}).reduce(
        (a, r) => a + r[3].length,
        0,
      ),
    0,
  )
  const stats = [
    count(cpus.length, 'processor'),
    count(total, 'GPIO'),
    count(parts, 'part'),
    count(pads, 'pad'),
  ].join(' · ')
  $('pin-totals').textContent = stats
  $('pin-audit').hidden = !total && !h.positions.length
  $('part-audit').hidden = !h.positions.length
  $('handoff').prepend(
    text('strong', stats + ' · ' + count(h.headers.length, 'header pair')),
  )
  $('handoff').append(
    text(
      'p',
      'Save design includes resolved profiles, pin assignments, board netlists and pending firmware choices. ' +
        h.evidence,
    ),
  )
  if (h.review.length) {
    const list = text('ul', '')
    for (const s of h.review) list.append(text('li', s))
    $('handoff').append(text('h3', 'Hardware snapshot review'), list)
  }
  if ($('pin-audit').hidden) return
  menu(
    'pin-cpu',
    cpus.map((c) => [
      c.id,
      c.id + ' · ' + c.platform + (c.ref ? ' ' + c.ref : ''),
    ]),
    $('pin-cpu').value,
  )
  menu('part-board', boardOptions(h), $('part-board').value)
  function renderParts() {
    if (!$('part-audit').open) return
    const p = h.positions.find((p) => p.id === $('part-board').value),
      pcb = h.boards[p?.type]
    const rows = []
    for (const [ref, [value, fp, dnp, pins]] of Object.entries(
      pcb?.parts ?? {},
    )) {
      const pairs = pins
        .map(([n, net]) => (n || '—') + ' ' + (net || '—'))
        .join(' · ')
      if (!includes([ref, value, fp, pairs].join(' '), $('pin-find').value))
        continue
      rows.push([
        ref,
        value + (dnp ? ' · DNP' : ''),
        fp || '—',
        pairs || 'No pads',
      ])
    }
    grid(
      $('part-rows'),
      ['Ref', 'Value', 'Footprint', 'Pads & local nets'],
      rows,
      'No matching parts.',
    )
  }
  function renderPins() {
    const cpu = cpus.find((p) => p.id === $('pin-cpu').value)
    const board = h.positions.find((p) => p.id === cpu?.board)
    const nets = netIndex(h.boards[board?.type]?.parts ?? {})
    const counts = new Map()
    for (const r of cpu?.gpio ?? [])
      counts.set(r.state, (counts.get(r.state) ?? 0) + 1)
    const filter = menu(
      'pin-state',
      [
        ['', 'Every pin'],
        ...[...counts].map(([s, n]) => [s, s + ' (' + n + ')']),
      ],
      $('pin-state').value,
    )
    const rows = []
    for (const row of cpu?.gpio ?? []) {
      const peers = (nets.get(row.net) ?? []).filter(
        (pair) => pair !== cpu.ref + '.' + row.pad,
      )
      const connections = row.users
        .map((u) => u.connection + ' ' + u.signal.toUpperCase())
        .join(' · ')
      const cells = [
        row.pin,
        row.pad ?? '—',
        row.net ?? '—',
        row.state,
        peers.join(', ') || '—',
        connections || '—',
      ]
      if (
        (filter && filter !== row.state) ||
        !includes(cells.join(' '), $('pin-find').value)
      )
        continue
      const trace = text('button', row.pin)
      trace.onclick = () => show('local', cpu.id, row.pin)
      cells[0] = trace
      cells[3] = text(
        'span',
        row.state,
        'pd-status ' + row.state.replace(' ', '-'),
      )
      rows.push(cells)
    }
    $('pin-map').disabled = !cpu?.gpio.length
    $('pin-map').onclick = () => show('local', cpu.id)
    $('pin-summary').replaceChildren(
      text(
        'strong',
        cpu
          ? rows.length +
              ' / ' +
              cpu.gpio.length +
              ' GPIOs · ' +
              [...counts].map(([name, n]) => n + ' ' + name).join(' · ')
          : 'No processor pins declared.',
      ),
      text(
        'small',
        'Select a GPIO to trace it. A board net can be fixed even when no bus uses it. NC marks an unconnected pad. Shared paths still need a firmware schedule.',
      ),
    )
    grid(
      $('pin-rows'),
      [
        'GPIO',
        'Pad',
        'Net',
        'Status',
        'Same net on this PCB',
        'Design endpoints',
      ],
      rows,
      'No matching pins.',
    )
  }
  $('pin-find').oninput = () => {
    renderPins()
    renderParts()
  }
  $('pin-state').onchange = renderPins
  $('pin-cpu').onchange = () => {
    $('pin-state').value = ''
    const cpu = cpus.find((c) => c.id === $('pin-cpu').value)
    if (cpu?.board) $('part-board').value = cpu.board
    renderPins()
    renderParts()
  }
  $('part-board').onchange = renderParts
  $('part-audit').ontoggle = renderParts
  $('pin-audit').ontoggle = () => {
    if ($('pin-audit').open) {
      renderPins()
      renderParts()
    }
  }
  if ($('pin-audit').open) {
    renderPins()
    renderParts()
  }
}

export function portExplorer() {
  let mode = 'wires',
    layer = 'all',
    target = '',
    drawing,
    refresh,
    lastKey,
    query = ''
  const panel = $('ports')
  const history = new Map()
  const preview = new Map()
  function wide(on) {
    panel.classList.toggle('pd-wide', on)
    document.body.classList.toggle('pd-open', on)
    $('pd-wide').textContent = on ? 'Exit full screen' : 'Full screen'
    if (panel.open) drawing?.read()
  }
  $('pd-wide').onclick = () => wide(!panel.classList.contains('pd-wide'))
  panel.ontoggle = () => {
    if (!panel.open) wide(false)
    else drawing?.read()
  }
  document.addEventListener('keydown', (e) => {
    if (e.key === 'Escape' && panel.classList.contains('pd-wide')) wide(false)
  })
  function switchTo(l, t = '', pin) {
    layer = l
    target = t
    jump('ports')
    const g = refresh()
    if (pin)
      requestAnimationFrame(() =>
        drawing.trace(
          g.links.findIndex((e) => e.pin === pin),
          true,
        ),
      )
  }
  $('pd-layer').onchange = (e) => {
    layer = e.target.value
    target = ''
    refresh()
  }
  $('pd-target').onchange = (e) => {
    target = e.target.value
    refresh()
  }
  for (const m of ['overview', 'wires'])
    $('pd-' + m).onclick = () => {
      mode = m
      refresh()
    }
  $('pd-more').onclick = () => drawing.zoom(0.76)
  $('pd-less').onclick = () => drawing.zoom(1 / 0.76)
  $('pd-fit').onclick = () => drawing.frame()
  $('pd-frame').onclick = () => drawing.selection()
  $('pd-clear').onclick = () => drawing.trace(-1)
  const resize = new ResizeObserver(() => {
    if (panel.open && !panel.hidden) drawing?.read()
  })
  resize.observe($('pd-map'))
  const phone = matchMedia('(max-width: 700px)')
  phone.onchange = () => {
    if (layer === 'usb' && !panel.hidden) refresh()
  }
  function update(state) {
    const { d, check, view, h, select, layout, disabled } = state
    panel.hidden = !d.components.length
    $('port-intro').hidden = !panel.hidden
    audit(h, switchTo)
    if (panel.hidden) return
    $('port-title').textContent =
      d.name + ' · ' + count(d.components.length, 'component')
    $('pd-expand').onclick = () => view.expand(true)
    $('pd-fold').onclick = () => view.expand(false)
    $('pd-expand').disabled = !view.hidden.size
    $('pd-fold').disabled = !view.roots.some(
      (g) => !Array.from(view.hidden.values()).includes(g),
    )
    const clock = h.clocks[0],
      codec = d.components.find((c) =>
        check.resolved.get(c.id)?.ports.some((p) => p.role === 'codec'),
      )
    const cards = d.connections.filter((c) =>
      d.buses.some((b) => b.id === c.bus && ['spi', 'sdio'].includes(b.type)),
    )
    $('pd-clock').hidden = !clock?.bclk
    $('pd-clock').textContent = 'Trace ' + (clock?.bclk ?? 'clock')
    $('pd-clock').onclick = () => {
      mode = 'wires'
      switchTo('audio', '', clock.bclk)
    }
    $('pd-codec').hidden = !codec
    $('pd-codec').onclick = () => switchTo('all', codec.id)
    $('pd-cards').hidden = !cards.length
    $('pd-cards').textContent =
      cards.length === 2 ? 'Both SDs' : 'Storage buses'
    $('pd-cards').onclick = () => switchTo('storage')
    if (!layer) layer = 'all'
    const types = [
      ['all', 'All connections'],
      ['signals', 'Signals'],
      ['i2c', 'I²C paths'],
      ['audio', 'Audio & TDM'],
      ['storage', 'Storage'],
    ]
    const usbTargets = [...check.usb.values()].sort(
      (a, b) => Number(!!b.selector) - Number(!!a.selector),
    )
    const haveUSB =
      usbTargets.length > 0 ||
      [...check.resolved.values()].some((p) => p.usbPort)
    if (haveUSB) types.push(['usb', 'USB routes'])
    $('pd-usb').onclick = () =>
      switchTo('usb', check.usb.has(target) ? target : '')
    if (h.processors.length)
      types.push(['services', 'Local I/O'], ['local', 'GPIO traces'])
    if (h.headers.length) types.push(['headers', 'Stack headers'])
    refresh = () => {
      layer = menu('pd-layer', types, layer)
      const usb = layer === 'usb'
      const local = ['local', 'services', 'usb'].includes(layer),
        headers = layer === 'headers'
      const targets = usb
        ? usbTargets.map((p) => {
            const board = h.processors.find(
              (cpu) => cpu.id === p.processor,
            )?.board
            const title = board?.startsWith('bay')
              ? board.replace(
                  /^bay(\d+)h(\d+)$/,
                  (_, b, n) => b + String.fromCharCode(64 + Number(n)),
                )
              : p.processor
            return [
              p.processor,
              title +
                ' · ' +
                check.resolved.get(p.processor).name.replace('miniMIDI ', ''),
            ]
          })
        : local
          ? h.processors.map((c) => [c.id, c.id + ' · ' + c.platform])
          : headers
            ? boardOptions(h).filter(([id]) =>
                h.headers.some((h) => h.to === id),
              )
            : [
                ['', 'All components'],
                ...d.components.map((c) => [
                  c.id,
                  c.id + ' · ' + (check.resolved.get(c.id)?.name ?? c.profile),
                ]),
              ]
      target = menu('pd-target', targets, target)
      $('pd-target').hidden = !targets.length
      $('pd-usb').hidden = usb || !haveUSB
      $('usb-panel').hidden = $('usb-controls').hidden = !usb
      if (usb)
        usbControls(
          {
            ...state,
            select: (id) => {
              wide(false)
              select(id)
            },
          },
          target,
          preview,
          refresh,
          (id) => {
            target = id
          },
        )
      for (const m of ['overview', 'wires'])
        $('pd-' + m).setAttribute('aria-pressed', mode === m)
      const portrait = usb && phone.matches
      panel.classList.toggle('usb-portrait', portrait)
      const opts = {
        portrait,
        mode,
        layer,
        target,
        focus: local || headers ? '' : target,
        preview,
      }
      for (const id of ['pd-fold', 'pd-expand'])
        $(id).hidden = local || headers || !view.roots.length
      const graph = makeGraph(d, check, view, h, opts)
      const key = [
        mode,
        layer,
        target,
        ...(usb && check.usb.has(target)
          ? [
              shownMode(check.usb.get(target), preview).id,
              portrait ? 'portrait' : 'wide',
            ]
          : []),
        ...new Set([...view.hidden.values()].map((g) => g.id)),
      ].join(':')
      if (key !== lastKey) {
        query = ''
        lastKey = key
      }
      const stored = d.extensions?.portLayout?.maps?.[key]
      const positions =
        stored && typeof stored === 'object' ? { ...stored } : {}
      const moves = history.get(key) ?? []
      function remember() {
        if (disabled) return
        moves.push({ ...positions })
        if (moves.length > 25) moves.shift()
        history.set(key, moves)
        $('pd-undo').disabled = false
      }
      $('pd-undo').disabled = disabled || !moves.length
      $('pd-undo').onclick = () => {
        layout(key, moves.pop())
        refresh()
      }
      function commit() {
        if (disabled) return
        layout(key, positions)
        $('pd-reset').disabled = !Object.keys(positions).length
      }
      $('pd-board').hidden = usb && !graph.blocks.length
      $('pd-nothing').hidden = !!graph.blocks.length
      $('pd-legend').replaceChildren()
      for (const type of new Set(graph.links.map((e) => e.kind))) {
        const swatch = text('span', labels[type] ?? type)
        swatch.style.setProperty('--swatch', palette[type])
        $('pd-legend').append(swatch)
      }
      function trace(e, siblings) {
        const info = $('pd-info')
        $('pd-count').textContent = e
          ? e.label +
            (siblings.length > 1 ? ' · ' + count(siblings.length, 'path') : '')
          : count(graph.blocks.length, 'block') +
            ' · ' +
            count(graph.links.length, mode === 'overview' ? 'path' : 'wire')
        info.textContent = e
          ? [...new Set(siblings.map((s) => s.desc))].join('  /  ')
          : disabled
            ? 'Repair the design draft to keep layout changes.'
            : usb
              ? 'Select a line to follow the data path. Driver and power checks still apply.'
              : layer === 'services'
                ? 'These paths show local memory, USB, control and storage. Choose GPIO traces for every processor pad.'
                : local
                  ? 'Each row follows one processor pad to the contacts on its PCB. Dashed lines have no recorded destination.'
                  : headers
                    ? 'Both rows of the stacking connector pair by pin number. NC marks an unused pad. Check physical orientation before assembly.'
                    : layer === 'signals' && d.stack
                      ? 'Open I²C paths for every switch and device on the control network.'
                      : layer === 'all' && d.stack
                        ? 'Select a pin to trace its path through the switches. Drag a heading to move a block. Choose Stack headers for all physical contacts.'
                        : 'Select a line or pin to follow it. Drag a heading to move a block, or the background to pan. Save design keeps the layout.'
        $('pd-frame').hidden = $('pd-clear').hidden = !e
        const ids = [
          ...new Set([...(e?.refs ?? []), ...siblings.flatMap((l) => l.refs)]),
        ]
        const choices = ids.map((id) => [id, id])
        menu('pd-path', choices, ids[0])
        $('pd-path').hidden = ids.length <= 1
        $('pd-go').textContent = e?.usb ? 'Show USB ports' : 'Show in Wiring'
        $('pd-go').hidden = !ids.length && !e?.usb
        $('pd-go').onclick = () => {
          if (e?.usb) return switchTo('usb', e.usb)
          const c = d.connections.find((c) => c.id === $('pd-path').value)
          if (c) {
            wide(false)
            view.trace(c, e.s)
          }
        }
      }
      drawing = draw($('pd-map'), graph, opts, positions, {
        trace,
        notice(s) {
          $('pd-info').textContent = s
        },
        move(id, xy) {
          remember()
          positions[id] = xy
          commit()
        },
        select(n) {
          if (n.usb) switchTo('usb', n.usb)
          else if (n.group) view.expand(true, n.group)
          else if (n.members?.length) {
            wide(false)
            select(n.members[0])
          }
        },
      })
      trace(null, [])
      $('pd-reset').disabled = disabled || !Object.keys(positions).length
      $('pd-reset').onclick = () => {
        remember()
        for (const id of Object.keys(positions)) delete positions[id]
        commit()
        refresh()
      }
      function search() {
        const rows = []
        graph.links.forEach((e, i) => {
          if (!includes(e.desc, query)) return
          const b = text('button', e.desc)
          b.onclick = () => {
            drawing.trace(i, true)
            $('pd-map').scrollIntoView({ block: 'center' })
          }
          rows.push(b)
        })
        $('pd-results').replaceChildren(
          ...(rows.length
            ? rows
            : [text('small', 'No matching connections in this view.')]),
        )
        $('pd-index-title').textContent = 'Find a connection · ' + rows.length
      }
      $('pd-query').value = query
      $('pd-query').oninput = (e) => {
        query = e.target.value
        search()
      }
      search()
      return graph
    }
    refresh()
  }
  return {
    update,
    usb(id = '') {
      switchTo('usb', id)
    },
    reset() {
      mode = 'wires'
      layer = ''
      target = query = ''
      lastKey = null
      history.clear()
      preview.clear()
      $('pin-find').value = ''
      $('pin-state').value = ''
      wide(false)
    },
  }
}
