import { palette } from './graph.mjs'
const svg = (node, attrs = {}, txt) => {
  const e = document.createElementNS('http://www.w3.org/2000/svg', node)
  for (const [k, v] of Object.entries(attrs)) e.setAttribute(k, v)
  if (txt !== undefined) e.textContent = txt
  return e
}
const cut = (s, n) => (s.length > n ? s.slice(0, n - 1) + '…' : s)
const finite = (n) => Number.isFinite(n) && Math.abs(n) < 1000000
function caption(
  s,
  x,
  y,
  size,
  color,
  anchor = 'start',
  weight = 500,
  extra = {},
) {
  return svg(
    'text',
    {
      x,
      y,
      fill: color,
      'text-anchor': anchor,
      'font-size': size,
      'font-weight': weight,
      ...extra,
    },
    s,
  )
}
function arrange(graph, options, positions) {
  const overview = options.mode === 'overview',
    local = ['local', 'headers'].includes(options.layer)
  const nodes = new Map(
    graph.blocks.map((n, i) => [
      n.id,
      { ...n, i, left: [], right: [], entries: n.entries ?? [] },
    ]),
  )
  const cols = [...new Set(graph.blocks.map((n) => n.rank))].sort(
    (a, b) => a - b,
  )
  const links = graph.links.map((link, i) => {
    const a = nodes.get(link.a),
      b = nodes.get(link.b)
    const forward = a.rank < b.rank || (a.rank === b.rank && a.i < b.i)
    const l = forward ? a : b,
      r = forward ? b : a
    const edge = { ...link, i, l, r, forward }
    l.right.push(edge)
    r.left.push(edge)
    return edge
  })
  let x = 24
  const board = options.layer === 'compute'
  const pitch = options.compact ? 20 : 28
  const gap = options.compact
    ? 65
    : board
      ? overview
        ? 258
        : 80
      : overview || local
        ? 198
        : options.layer === 'signals'
          ? 125
          : 140
  for (const rank of cols) {
    const column = [...nodes.values()].filter((n) => n.rank === rank)
    let y = 22,
      maxWidth = 0
    for (const n of column) {
      const precedence = (e) =>
        e.kind === 'clock' ? 1 : e.kind === 'gpio' ? 2 : 0
      n.left.sort((a, b) => a.l.i - b.l.i || precedence(a) - precedence(b))
      n.right.sort((a, b) => a.r.i - b.r.i || precedence(a) - precedence(b))
      const both = n.left.length && n.right.length
      n.w = both
        ? options.layer === 'signals'
          ? 256
          : 292
        : local
          ? 266
          : options.layer === 'signals'
            ? 193
            : 216
      if (board && !overview) n.w = 187
      if (options.compact) {
        n.w = 156
        if (n.cpu) n.title = n.title.split(' · ').slice(1).join(' · ')
        if (n.primary && !options.debug) {
          n.title = n.title.replace(' A0', '')
          n.sub = 'Base pins · TDM'
        }
      }
      const extra = []
      if (n.entries.length) {
        for (const entry of n.entries) {
          const last = extra.at(-1)
          if (last && (last + entry).length < Math.floor(n.w / 7.6) - 4)
            extra[extra.length - 1] += ' · ' + entry
          else extra.push(entry)
        }
      }
      n.notes = extra.concat(n.lines)
      n.offset = 56 + 18 * n.notes.length
      const slots = [n.left, n.right].map((list, i) => {
        const pins = new Map()
        for (const e of list) {
          const source = i ? e.forward : !e.forward
          const text = (source ? e.left : e.right) || '—'
          const id =
            (source &&
            (!overview ||
              e.kind === 'clock' ||
              e.kind === 'switch' ||
              options.layer === 'compute') &&
            !e.missing
              ? e.net
              : e.i) +
            ' ' +
            text
          if (!pins.has(id))
            pins.set(id, {
              text,
              edges: [],
              y: n.offset + 18 + pins.size * pitch,
            })
          const pin = pins.get(id)
          pin.edges.push(e)
          e[i ? 'lp' : 'rp'] = pin
        }
        return [...pins.values()]
      })
      n.slots = slots
      n.h = n.offset + 12 + pitch * Math.max(slots[0].length, slots[1].length)
      n.x = x
      n.y = y
      const saved = positions?.[n.id]
      if (Array.isArray(saved) && saved.length === 2 && saved.every(finite))
        [n.x, n.y] = saved
      maxWidth = Math.max(maxWidth, n.w)
      y += n.h + 22
    }
    x += maxWidth + gap
  }
  // Align a leaf with its parent instead of routing across unused space in its column.
  for (const rank of cols.slice().reverse()) {
    let floor = 22
    const column = [...nodes.values()].filter((n) => n.rank === rank)
    for (const n of column) {
      if (positions[n.id] || local || options.compact) continue
      const peers = new Set([
        ...n.left.map((e) => e.l),
        ...n.right.map((e) => e.r),
      ])
      if (peers.size === 1) {
        const edge = n.left[0] ?? n.right[0]
        const diff =
          n === edge.l
            ? edge.r.y + edge.rp.y - edge.lp.y
            : edge.l.y + edge.lp.y - edge.rp.y
        if (rank === cols.at(-1) || rank === cols[0])
          n.y = Math.max(floor, diff)
      }
      n.y = Math.max(floor, n.y)
      floor = n.y + n.h + 20
    }
  }
  // Align processor ports to the corresponding rows on the surrounding devices.
  // Never apply saved offsets to another node. Dragging only moves the chosen block.
  for (const n of nodes.values()) {
    if (
      !n.primary ||
      options.compact ||
      options.layer === 'i2c' ||
      [...nodes.values()].some((q) => q !== n && q.rank === n.rank)
    )
      continue
    for (const [side, pins] of n.slots.entries()) {
      let previous = n.offset - 10
      for (const pin of pins) {
        const edge = pin.edges[0]
        const other = side ? edge.r : edge.l
        const remote = side ? edge.rp : edge.lp
        const col = [...nodes.values()].filter((q) => q.rank === other.rank)
        const ordinal = col
          .slice(0, col.indexOf(other))
          .reduce((acc, q) => acc + q.h + 22, 0)
        const top = positions[other.id] ? 22 + ordinal : other.y
        pin.y = Math.max(
          previous + 28,
          top + remote.y - (positions[n.id] ? 22 : n.y),
        )
        previous = pin.y
      }
      n.h = Math.max(n.h, previous + 19)
    }
  }
  if (board && !options.portrait) {
    const source = [...nodes.values()].find((n) => n.primary)
    if (source && !positions[source.id]) {
      const others = [...nodes.values()].filter((n) => n !== source)
      source.y = Math.max(
        22,
        (Math.max(...others.map((n) => n.y + n.h)) + 22 - source.h) / 2,
      )
    }
  }
  if (options.portrait) stackRows(nodes, cols, positions, options.simple)
  return { nodes, links }
}
// On a phone the processor sits above the switches. Reuse the same graph,
// hit targets, traces and drag logic, with one row per circuit stage.
function stackRows(nodes, cols, positions, simple) {
  let y = 20
  for (const rank of cols) {
    const row = [...nodes.values()].filter((n) => n.rank === rank)
    let x = 20
    for (const n of row) {
      n.w = row.length === 1 ? 358 : 170
      n.padTop = simple && n.left.length ? 28 : 0
      n.h =
        n.padTop +
        60 +
        n.notes.length * 18 +
        (n.right.length ? 25 : 0) +
        (n.cpu ? 23 : 0)
      n.x = x
      n.y = y
      const saved = positions[n.id]
      if (Array.isArray(saved) && saved.length === 2 && saved.every(finite))
        [n.x, n.y] = saved
      x += n.w + 18
      for (const [side, pins] of n.slots.entries()) {
        if (!side && n !== row[0] && pins.at(-1)?.edges[0].kind === 'switch')
          pins.unshift(pins.pop())
        pins.forEach((pin, i) => {
          pin.x = ((i + 0.5) * n.w) / pins.length
          pin.y = side ? n.h : 0
          pin.caption = pin.text
            .replace(/^(U\d+|J\d+|PHY) /, '')
            .replace(/ · JP\d+$/, '')
            .replace(/S · .*/, 'S')
        })
      }
    }
    y += Math.max(...row.map((n) => n.h)) + 48
  }
}
function verticalWire(e, overview) {
  const x = e.l.x + e.lp.x,
    y = e.l.y + e.lp.y,
    u = e.r.x + e.rp.x,
    v = e.r.y + e.rp.y
  const slot = e.r.slots[0].indexOf(e.rp)
  const fraction = (1 + slot) / (e.r.slots[0].length + 1)
  const t = y + (v - y) * (u < x ? fraction : 1 - fraction)
  const d = overview
    ? 'M' +
      x +
      ' ' +
      y +
      ' C' +
      x +
      ' ' +
      t +
      ' ' +
      u +
      ' ' +
      t +
      ' ' +
      u +
      ' ' +
      v
    : 'M' + x + ' ' + y + ' V' + t + ' H' + u + ' V' + v
  for (const p of e.strokes) p.setAttribute('d', d)
  for (const { arrow, onRight } of e.arrows)
    arrow.setAttribute(
      'transform',
      'translate(' +
        (onRight ? u : x) +
        ' ' +
        (onRight ? v - 6 : y + 6) +
        ') rotate(' +
        (onRight ? 90 : -90) +
        ')',
    )
}
const bounds = (nodes) => {
  const all = [...nodes]
  if (!all.length) return [0, 0, 500, 280]
  const x = Math.min(...all.map((n) => n.x)) - 20,
    y = Math.min(...all.map((n) => n.y)) - 20
  return [
    x,
    y,
    Math.max(...all.map((n) => n.x + n.w)) + 20 - x,
    Math.max(...all.map((n) => n.y + n.h)) + 20 - y,
  ]
}
export function draw(canvas, graph, opts, positions, actions) {
  const { nodes, links } = arrange(graph, opts, positions)
  const compute = opts.layer === 'compute'
  const overview = opts.mode === 'overview',
    local = opts.layer === 'local'
  const wires = svg('g'),
    junctions = svg('g', { 'pointer-events': 'none' }),
    blocks = svg('g')
  canvas.replaceChildren(wires, junctions, blocks)
  let box, original, gesture, selected
  const paint = () => canvas.setAttribute('viewBox', box.join(' '))
  function frame(items = nodes.values(), fit = true) {
    const [x, y, w, h] = bounds(items)
    const width = canvas.clientWidth || 800,
      height = canvas.clientHeight || 480
    const scale = fit
      ? Math.max(0.82, w / width, h / height)
      : Math.max(0.8, Math.min(1.25, Math.max(w / width, h / height)))
    box = [
      x + Math.min(0, (w - scale * width) / 2),
      y + Math.min(0, (h - scale * height) / 2),
      scale * width,
      scale * height,
    ]
    paint()
  }
  function zoom(k, p) {
    if (!box) return
    if (box[2] * k < 140 || box[2] * k > 150000) return
    const [x, y, w, h] = box
    const cx = p?.x ?? x + w / 2,
      cy = p?.y ?? y + h / 2
    box = [cx + (x - cx) * k, cy + (y - cy) * k, w * k, h * k]
    paint()
  }
  function highlight(e, focus = false) {
    selected = e
    const participants = new Set(),
      siblings = links.filter((l) => e && e.net === l.net)
    for (const l of links) {
      const on = e && l.net === e.net
      if (on) {
        participants.add(l.a)
        participants.add(l.b)
      }
      l.el.classList.toggle('pd-dim', !!e && !on)
      l.el.classList.toggle('pd-lit', !!on)
      l.dot?.classList.toggle('pd-dim', !!e && !on)
    }
    for (const n of nodes.values())
      n.el.classList.toggle('pd-dim', !!e && !participants.has(n.id))
    actions.trace(e, siblings)
    if (focus && e && opts.portrait)
      frame([...nodes.values()].filter((n) => participants.has(n.id)))
    else if (focus && e) {
      frame(
        siblings.flatMap((wire) => [
          {
            x: wire.l.x + wire.l.w - 153,
            y: wire.l.y + wire.lp.y - 65,
            w: 153,
            h: 130,
          },
          { x: wire.r.x, y: wire.r.y + wire.rp.y - 65, w: 153, h: 130 },
        ]),
      )
    }
  }
  function bindTrace(el, e) {
    el.addEventListener('click', (ev) => {
      if (gesture?.moved) return
      ev.stopPropagation()
      highlight(e)
    })
    el.addEventListener('keydown', (ev) => {
      if (['Enter', ' '].includes(ev.key)) {
        ev.preventDefault()
        highlight(e, true)
      }
    })
  }
  // Shared outputs use the same trunk. Dots identify taps, crossings have a white bridge.
  function route() {
    const tracks = new Map(),
      forks = new Map()
    for (const e of links) {
      if (opts.portrait) {
        verticalWire(e, overview)
        continue
      }
      const id = e.l.id + '-' + e.lp.y
      if (!tracks.has(id)) tracks.set(id, tracks.size)
      const x = e.l.x + e.l.w,
        y = e.l.y + e.lp.y,
        u = e.r.x,
        v = e.r.y + e.rp.y
      const col =
        x +
        (u - x) *
          (e.kind === 'clock'
            ? e.s === 'bclk'
              ? 0.32
              : 0.48
            : 0.18 + ((tracks.get(id) * 5) % 17) * 0.039)
      const color = palette[e.kind] ?? palette.unknown
      const dx = u - x
      const t =
        compute && overview
          ? opts.debug
            ? col
            : x +
              dx *
                (opts.compact
                  ? e.kind === 'clock'
                    ? 0.65
                    : 0.38
                  : e.kind === 'clock'
                    ? 0.26
                    : 0.14)
          : overview
            ? x + dx * 0.5
            : col
      const path =
        overview && !compute && dx > 0
          ? 'M' +
            x +
            ' ' +
            y +
            ' C ' +
            (x + dx * 0.55) +
            ' ' +
            y +
            ' ' +
            (u - dx * 0.55) +
            ' ' +
            v +
            ' ' +
            u +
            ' ' +
            v
          : dx > 10
            ? 'M' + x + ' ' + y + ' H' + t + ' V' + v + ' H' + u
            : 'M' +
              x +
              ' ' +
              y +
              ' h24 V' +
              (Math.min(e.l.y, e.r.y) - 11) +
              ' H' +
              (u - 24) +
              ' V' +
              v +
              ' H' +
              u
      for (const p of e.strokes) p.setAttribute('d', path)
      const mid = overview && !compute ? (y + v) / 2 : v
      for (const { arrow, onRight } of e.arrows) {
        arrow.setAttribute(
          'transform',
          'translate(' +
            (onRight ? u - 7 : x + 7) +
            ' ' +
            (onRight ? v : y) +
            ') scale(' +
            (onRight ? 1 : -1) +
            ' 1)',
        )
      }
      if (e.tag)
        e.tag.setAttribute(
          'transform',
          'translate(' +
            (compute ? x + dx * 0.64 : (x + u) / 2) +
            ' ' +
            mid +
            ')',
        )
      if (e.dot) {
        const id = e.l.id + ':' + e.lp.y
        if (!forks.has(id)) forks.set(id, [])
        forks.get(id).push({ e, t, y, v, color })
      }
    }
    for (const family of forks.values()) {
      for (const { e, t, y, v } of family) {
        e.dot.setAttribute('cx', t)
        e.dot.setAttribute('cy', v)
        e.dot.setAttribute(
          'visibility',
          family.length > 1 &&
            family.some(
              (q) => q.e !== e && ((y <= v && v < q.v) || (y >= v && v > q.v)),
            )
            ? 'visible'
            : 'hidden',
        )
      }
    }
    for (const n of nodes.values())
      n.el.setAttribute('transform', 'translate(' + n.x + ' ' + n.y + ')')
  }
  for (const e of links) {
    const color = palette[e.kind] ?? palette.unknown
    const group = svg('g', {
      class: 'pd-trace',
      'data-wire': e.i,
      'data-link': e.c?.id ?? '',
      'data-links': e.refs.join(' '),
      'data-net': e.net,
      tabindex: 0,
      role: 'button',
      'aria-label': e.desc,
    })
    group.append(svg('title', {}, e.desc))
    e.strokes = [
      svg('path', { stroke: 'white', 'stroke-width': 6, fill: 'none' }),
      svg('path', {
        stroke: color,
        'stroke-width': overview ? 2.8 : 2.4,
        'stroke-dasharray': e.missing || e.ghost ? '5 5' : 'none',
        fill: 'none',
        class: 'pd-live',
      }),
      svg('path', { stroke: 'transparent', 'stroke-width': 17, fill: 'none' }),
    ]
    group.append(...e.strokes)
    e.arrows = []
    if (overview && e.dir)
      for (const onRight of e.dir === 2
        ? [true, false]
        : [e.forward === (e.dir === 1)]) {
        const arrow = svg('path', { d: 'M-10 -5 L0 0 L-10 5 Z', fill: color })
        e.arrows.push({ arrow, onRight })
        group.append(arrow)
      }
    wires.append(group)
    e.el = group
    bindTrace(group, e)
    if (opts.portrait) continue
    if ((overview || local) && !opts.compact) {
      const width = Math.min(185, Math.max(46, e.label.length * 7.7 + 16))
      const tag = (e.tag = svg('g'))
      tag.append(
        svg('rect', {
          x: -width / 2,
          y: -10,
          width,
          height: 20,
          rx: 5,
          fill: '#fff',
          stroke: '#d3e2ea',
        }),
        caption(cut(e.label, 22), 0, 4, 12.5, color, 'middle', 650),
      )
      group.append(tag)
    } else {
      e.dot = svg('circle', {
        r: 4.7,
        fill: color,
        stroke: 'white',
        'stroke-width': 1,
      })
      junctions.append(e.dot)
    }
  }
  for (const n of nodes.values()) {
    const color = n.primary ? '#0c5853' : (palette[n.kind] ?? '#294962')
    const g = (n.el = svg('g', { 'data-node': n.id }))
    if (n.cpu || n.cpuIds?.length)
      g.dataset.cpus = (n.cpuIds ?? [n.cpu]).join(' ')
    const handle = svg('g', {
      class: 'pd-handle',
      tabindex: 0,
      role: 'button',
      'aria-label': n.title + ' · Move with arrow keys. Select with Enter.',
    })
    const limit = Math.floor(n.w / 8.6) - 3
    g.append(
      svg('rect', {
        x: 0,
        y: 3,
        width: n.w,
        height: n.h,
        rx: 11,
        fill: '#cfdee5',
      }),
      svg('rect', {
        x: 0,
        y: 0,
        width: n.w,
        height: n.h,
        rx: 11,
        fill: 'white',
        stroke: color,
        'stroke-width': 1.3,
        'stroke-dasharray': overview && n.group ? '5 3' : 'none',
      }),
    )
    handle.append(
      svg('title', {}, n.title + ' · ' + n.sub),
      svg('path', {
        d:
          'M0 11 Q0 0 11 0 H' +
          (n.w - 11) +
          ' Q' +
          n.w +
          ' 0 ' +
          n.w +
          ' 11 V51 H0 Z',
        fill: overview ? '#e7f2f6' : color,
      }),
      caption(
        cut(n.title, limit),
        12,
        21,
        15.5,
        overview ? '#17324c' : 'white',
        'start',
        720,
      ),
      caption(
        cut(
          n.group
            ? (n.cpuIds?.length
                ? n.cpuIds.length + ' processors'
                : n.members.length + ' parts') + ' · open group'
            : n.sub,
          Math.floor(n.w / 7) - 4,
        ),
        12,
        39,
        12.3,
        overview ? color : '#e4f2fa',
      ),
    )
    if (!opts.portrait)
      for (let i = 0; i < 6; i++)
        handle.append(
          svg('circle', {
            cx: n.w - 18 + (i % 2) * 5,
            cy: 18 + Math.floor(i / 2) * 6,
            r: 1.35,
            fill: overview ? color : '#c6deea',
          }),
        )
    if (n.padTop)
      handle.setAttribute('transform', 'translate(0 ' + n.padTop + ')')
    g.append(handle)
    n.notes.forEach((s, i) =>
      g.append(
        caption(
          cut(s, Math.floor(n.w / 7.2) - 3),
          11,
          69 + i * 18 + (n.padTop || 0),
          12.4,
          '#405e73',
        ),
      ),
    )
    n.slots.forEach((list, side) => {
      for (const pin of list) {
        const e = pin.edges[0],
          x = side ? n.w : 0,
          color = palette[e.kind] ?? palette.unknown
        const l = svg('g', { class: 'pd-pin', 'data-signal': e.s ?? '' })
        if (opts.portrait) {
          l.append(
            svg('title', {}, pin.edges.map((e) => e.desc).join(' · ')),
            svg('circle', {
              cx: pin.x,
              cy: pin.y,
              r: 5,
              stroke: color,
              fill: 'white',
              'stroke-width': 2.5,
            }),
          )
          if (side || n.cpu || n.padTop)
            l.append(
              caption(
                cut(
                  opts.simple && list.length > 3
                    ? pin.caption
                        .replace(/  +/g, ' ')
                        .replace(/^(GP[0-9]+) .+$/, '$1')
                    : compute && list.length > 2
                      ? pin.caption.split(' ')[0]
                      : pin.caption,
                  Math.floor(n.w / list.length / 7.1),
                ),
                pin.x,
                !side && n.padTop ? 19 : n.h - 12,
                13,
                color,
                'middle',
                650,
              ),
            )
          bindTrace(l, e)
          g.append(l)
          continue
        }
        const max = Math.floor(
          (n.w / (n.left.length && n.right.length ? 2 : 1) - 17) / 7.9,
        )
        l.append(
          svg('title', {}, pin.edges.map((e) => e.desc).join('\n')),
          svg('circle', {
            cx: x,
            cy: pin.y,
            r: 6,
            fill: 'white',
            stroke: color,
            'stroke-width': 2.5,
          }),
          svg('circle', { cx: x, cy: pin.y, r: 2.5, fill: color }),
          caption(
            cut(
              opts.compact && overview && !side && e.kind === 'clock'
                ? pin.text.replace(' / GP', '/') + ' · BCLK/FS'
                : opts.compact &&
                    overview &&
                    !side &&
                    e.label === 'Shared D0–D3'
                  ? 'D0–D3 · ' + pin.text
                  : pin.text,
              max,
            ),
            x + (side ? -13 : 13),
            pin.y + 4,
            13.2,
            color,
            side ? 'end' : 'start',
            650,
            { 'font-family': 'ui-monospace, monospace' },
          ),
        )
        bindTrace(l, e)
        g.append(l)
      }
    })
    blocks.append(g)
    handle.onpointerdown = (ev) => {
      if (ev.button !== 0 || !ev.isPrimary) return
      ev.stopPropagation()
      begin(ev, n)
    }
    handle.onkeydown = (ev) => {
      if (ev.key === 'Enter' || ev.key === ' ') {
        ev.preventDefault()
        actions.select(n)
        return
      }
      const change = {
        ArrowUp: [0, -1],
        ArrowDown: [0, 1],
        ArrowLeft: [-1, 0],
        ArrowRight: [1, 0],
      }[ev.key]
      if (!change) return
      ev.preventDefault()
      const start = { x: n.x, y: n.y }
      n.x += change[0] * 12
      n.y += change[1] * 12
      route()
      save(n, start)
    }
  }
  function save(n, previous) {
    if (
      [...nodes.values()].some(
        (p) =>
          p !== n &&
          n.x < p.x + p.w + 6 &&
          p.x < n.x + n.w + 6 &&
          n.y < p.y + p.h + 6 &&
          p.y < n.y + n.h + 6,
      )
    ) {
      n.x = previous.x
      n.y = previous.y
      route()
      actions.notice('These blocks would overlap. Move the other block first.')
      return
    }
    actions.move(n.id, [Math.round(n.x), Math.round(n.y)])
  }
  function begin(ev, n) {
    canvas.setPointerCapture(ev.pointerId)
    original = canvas.getScreenCTM().inverse()
    const p = new DOMPoint(ev.clientX, ev.clientY).matrixTransform(original)
    gesture = {
      n,
      p,
      x: n ? n.x : box[0],
      y: n ? n.y : box[1],
      id: ev.pointerId,
      moved: false,
    }
  }
  canvas.onpointerdown = (ev) => {
    if (
      ev.button === 0 &&
      ev.isPrimary &&
      !ev.target.closest('.pd-trace,.pd-pin')
    )
      begin(ev, null)
  }
  canvas.onpointermove = (ev) => {
    if (ev.pointerId !== gesture?.id) return
    const { n, p, x, y } = gesture
    const cur = new DOMPoint(ev.clientX, ev.clientY).matrixTransform(original),
      dx = cur.x - p.x,
      dy = cur.y - p.y
    if (!gesture.moved && Math.hypot(dx, dy) < 4) return
    gesture.moved = true
    if (n) {
      n.x = Math.round(x + dx)
      n.y = Math.round(y + dy)
      route()
    } else {
      box[0] = x - dx
      box[1] = y - dy
      paint()
    }
  }
  function end(ev) {
    if (ev.pointerId !== gesture?.id) return
    const { n, moved, x, y } = gesture
    gesture = null
    if (moved && n) save(n, { x, y })
    else if (!moved && n && ev.type === 'pointerup') actions.select(n)
    else if (!moved) highlight(null)
  }
  canvas.onpointerup = canvas.onpointercancel = end
  canvas.onwheel = (ev) => {
    if (!ev.ctrlKey && !ev.metaKey) return
    ev.preventDefault()
    zoom(
      ev.deltaY > 0 ? 1.18 : 1 / 1.18,
      new DOMPoint(ev.clientX, ev.clientY).matrixTransform(
        canvas.getScreenCTM().inverse(),
      ),
    )
  }
  route()
  frame(
    nodes.values(),
    opts.simple ||
      ['usb', 'compute', 'bus'].includes(opts.layer) ||
      (canvas.clientWidth > 760 &&
        Math.max(...[...nodes.values()].map((n) => n.y + n.h), 0) < 1010),
  )
  return {
    zoom,
    frame: () => frame(),
    read: () =>
      frame(
        nodes.values(),
        opts.simple ||
          ['usb', 'compute', 'bus'].includes(opts.layer) ||
          (canvas.clientWidth > 760 &&
            Math.max(...[...nodes.values()].map((n) => n.y + n.h), 0) < 1010),
      ),
    trace: (i, focus) => highlight(links[i], focus),
    selection: () => highlight(selected, true),
  }
}
