;(() => {
  'use strict'
  const spec = JSON.parse(document.getElementById('panelModel').textContent)
  const $ = (id) => document.getElementById(id)
  let twin = null
  // Capture the untouched template before inserting interactive pins or loading local edits.
  const originalDoc = document.documentElement ? '<!doctype html>\n' + document.documentElement.outerHTML : ''
  const svg = $('layout'),
    list = $('catalog'),
    search = $('lookup')
  const filters = [...document.querySelectorAll('[data-circuit]')]
  const lineArt = [...svg.querySelectorAll('[data-step]')],
    items = [...list.querySelectorAll('[data-row]')]
  const frame = [-9, -8, 228, 230],
    boards = [1, 3, 208, 206]
  let selected = 0,
    group = 'plan',
    diagram = false,
    view = frame,
    shown = [],
    drag = null
  const manualViews = new Map(),
    number = (n) => (n >= 1001 ? 'X' + (n - 1000) : String(n).padStart(3, '0'))
  function setBox(bounds) {
    view = bounds.slice()
    svg.setAttribute('viewBox', view.join(' '))
  }
  function moveTo(bounds) {
    setBox(bounds)
    manualViews.set(diagram, view)
  }
  function boundsFor(points, pad = 10) {
    if (!points.length) return frame
    const x = points.map((p) => 210 - p[0]),
      y = points.map((p) => 210 - p[1]),
      l = Math.min(...x),
      r = Math.max(...x),
      t = Math.min(...y),
      b = Math.max(...y)
    const w = Math.max(29, r - l + 2 * pad),
      h = Math.max(29, b - t + 2 * pad)
    return [(r + l - w) / 2, (b + t - h) / 2, w, h]
  }
  function fit() {
    if (twin?.pinMode) return twin.fitPins()
    manualViews.delete(diagram)
    if (diagram) return setBox(spec.diagrams[diagram].crop)
    if (selected) {
      if (twin?.active)
        return setBox(
          boundsFor([selected, ...twin.peers(selected).filter(included)].flatMap(directPoints), 9),
        )
      const r = spec.lines[selected]
      if (logical) return setBox(boundsFor([selected, ...peersOf(selected)].flatMap(directPoints), 9))
      return setBox(boundsFor(r.pair ? [...r.pts, ...spec.lines[r.pair].pts] : r.pts, 9))
    }
    if (group === 'mix' && !search.value) return setBox([4, -2, 185, 217])
    if (group === 'board' && !search.value) return setBox([55, 74, 107, 68])
    if (['base', 'all', 'plan', 'stack'].includes(group) && !search.value) return setBox(frame)
    setBox(boundsFor(shown.flatMap(directPoints), 12))
  }
  function zoom(factor, anchor) {
    const [x, y, w, h] = view,
      span = Math.max(w, h),
      base = diagram ? Math.max(...spec.diagrams[diagram].size) : 230
    const scale = Math.max((0.035 * base) / span, Math.min(factor, (base * 1.35) / span))
    const dx = anchor ? anchor.x - x : w / 2,
      dy = anchor ? anchor.y - y : h / 2
    moveTo([x + (1 - scale) * dx, y + (1 - scale) * dy, w * scale, h * scale])
  }
  svg.addEventListener(
    'wheel',
    (e) => {
      if (!e.deltaY || !svg.getScreenCTM()) return
      e.preventDefault()
      const anchor = new DOMPoint(e.clientX, e.clientY).matrixTransform(svg.getScreenCTM().inverse())
      zoom(Math.exp(Math.max(-0.55, Math.min(0.55, e.deltaY * (e.deltaMode === 1 ? 0.032 : 0.002)))), anchor)
      if (drag) drag.moved = true
    },
    { passive: false },
  )
  function mark(o) {
    const layer = $('focusMark')
    layer.replaceChildren()
    if (!o) return
    for (const [x, y] of [o.pts[0], o.pts.at(-1)]) {
      for (const [color, width, radius] of [
        ['#fff', 0.87, 2],
        ['#172733', 0.57, 2],
        [o.color, 0.31, 2],
      ]) {
        const ring = document.createElementNS('http://www.w3.org/2000/svg', 'circle')
        for (const [key, value] of Object.entries({
          cx: x,
          cy: y,
          r: radius,
          fill: 'none',
          stroke: color,
          'stroke-width': width,
        }))
          ring.setAttribute(key, value)
        layer.append(ring)
      }
    }
  }
  const done = new Set(),
    store = 'minimidi.explorer.r9.checks'
  const added = new Set(['b', 'c', 'd', 'p', 'mic', 'dp', 'dac', 'host']),
    extras = [...document.querySelectorAll('[data-extra]')]
  const core = spec.core,
    bank = spec.bank
  function configure(next) {
    const peers = ['b', 'c', 'd'].filter((k) => added.has(k))
    const stack = peers.length ? [...bank.bus, ...peers.flatMap((k) => bank[k])] : []
    const extra = new Set(stack)
    for (const key of added) for (const n of bank[key]) extra.add(n)
    if (added.has('p')) for (const k of peers) for (const n of bank['p' + k]) extra.add(n)
    const full = core.concat([...extra]).sort((a, b) => a - b)
    const first = full.filter((n) => spec.lines[n].state !== 'later')
    const last = full.filter((n) => spec.lines[n].state === 'later')
    const parked = Object.keys(spec.lines)
      .map(Number)
      .filter((n) => spec.lines[n].state === 'park')
    const allOn = added.size === extras.length
    const info = ['A runs the synth, sequencer and routing.']
    if (peers.length)
      info.push(
        'GP2/3 carry control, GP8/9 carry clocks. Only A drives GP4, C drives GP5 and B drives GP6 when present.',
      )
    if (added.has('c')) info.push('Keep B’s signal leads off while it is unpowered.')
    if (added.has('d'))
      info.push(
        'D listens on the three data lanes. ' +
          (added.has('dp')
            ? 'Use 009 only with D’s USB removed and 010 in place.'
            : 'Use setup USB for D. Leave 009 off.'),
      )
    if (added.has('p')) info.push('Check the port map in R49 before use.')
    if (added.has('host'))
      info.push('Use the dedicated USB-C plug. Lead 121 requires the protected hub output.')
    if (added.has('mic')) info.push('Mic 2 shares A GP18, GP19 and GP21 with mic 1. It uses the right slot.')
    if (added.has('dac')) info.push('DAC uses A’s GP18/19 plus GP22. Check support first.')
    if (!extra.size)
      info.push(
        'Fit the SD, OLED, mic 1, amp, speaker and strip. Verify the separate 5 V feed before use. The right USB socket remains unused in this view.',
      )
    const subtitle =
      'A' +
      peers
        .map((k) => ({ b: 'C', c: 'B', d: 'D' })[k])
        .sort()
        .map((k) => ' + ' + k)
        .join('')
    spec.groups.plan = {
      name: 'My wiring',
      title: allOn ? 'Full bench · A, B, C, D + probe' : subtitle + ' · panel',
      note: allOn
        ? 'Both mics, DAC, speaker and black hub. Wire unpowered. D uses the external pair with USB removed. Keep 121 off until Hub power checks pass.'
        : info.join(' '),
      nums: full,
      pic: 'mounted',
    }
    spec.groups.now = {
      name: 'Panel wiring',
      title: 'Fit with power disconnected',
      note: 'Check each header and ground. Include the top SWD leads for A, B and C when selected. Keep signals isolated from unpowered boards. Read Connect later before power.',
      nums: first,
      pic: 'mounted',
    }
    spec.groups.later = {
      name: 'Connect later',
      title: 'After label and power checks',
      note: 'Check polarity, protection and total load first. Verify speaker polarity on its existing pair. Disconnect D’s USB before fitting 009. The rear input goes last. Lead 121 requires a protected switched output.',
      nums: last,
      pic: 'rearin',
    }
    spec.groups.parked = {
      name: 'Leave open',
      title: 'Label and insulate these ends',
      note: 'Independent of selection. Leave GP7 open. GP26 and GP28 are wired and unassigned. Keep the GP27 shunt off. Leave 091–092 open for R50.',
      nums: parked,
      pic: 'pio',
    }
    $('loadFull').setAttribute('aria-pressed', String(allOn))
    $('resetPanel').setAttribute('aria-pressed', String(added.size === 0))
    for (const [id, title, n] of [
      ['now', 'Panel wiring', first.length],
      ['later', 'Connect later', last.length],
      ['openEnds', 'Leave open', parked.length],
    ])
      $(id).textContent = title + ' · ' + n
    spec.groups.delta = {
      name: 'Extras',
      title: 'Add to the standard A panel',
      note: info.slice(1).join(' '),
      nums: [...extra].sort((a, b) => a - b),
      pic: 'mounted',
    }
    spec.groups.stack = {
      name: 'Shared bus',
      title: 'I²C and TDM · ' + subtitle,
      note: 'Common signal ground, control, clocks, three audio lanes and the two separate GP26 and GP28 spare lines. Keep GP7 reserved. Disconnect signals to unpowered boards.',
      nums: stack.slice().sort((a, b) => a - b),
      pic: 'syb',
    }
    $('onlyExtras').disabled = !extra.size
    $('stackOnly').disabled = !peers.length
    $('summary').textContent =
      core.length + ' standard  +  ' + extra.size + ' extra  =  ' + full.length + ' leads'
    for (const b of extras) b.setAttribute('aria-pressed', String(added.has(b.dataset.extra)))
    if (twin?.active) twin.config()
    if (!spec.groups[next].nums.length) next = 'plan'
    if (diagram) showDiagram(false)
    browse(next)
  }
  $('loadFull').onclick = () => {
    for (const b of extras) added.add(b.dataset.extra)
    configure('plan')
  }
  for (const [id, k] of [
    ['now', 'now'],
    ['later', 'later'],
    ['openEnds', 'parked'],
  ])
    $(id).onclick = () => configure(k)
  $('resetPanel').onclick = () => {
    added.clear()
    configure('plan')
  }
  $('showPlan').onclick = () => configure('plan')
  $('onlyExtras').onclick = () => configure('delta')
  $('stackOnly').onclick = () => configure('stack')
  for (const b of extras)
    b.onclick = () => {
      const k = b.dataset.extra
      if (added.has(k)) {
        added.delete(k)
        if (k === 'd') added.delete('dp')
      } else {
        added.add(k)
        if (k === 'dp') added.add('d')
      }
      configure(['delta', 'now', 'later'].includes(group) ? group : 'plan')
    }

  let sizes = spec.stock.slice(),
    checkedOnly = false,
    unchecked = false,
    wholeList = false,
    axis = 'stage',
    cache = '',
    logical = true,
    globalSearch = true
  const axes = Object.keys(spec.modes),
    fields = Object.keys(spec.labels)
  const chosen = Object.fromEntries(fields.map((x) => [x, new Set()]))
  const memory = {},
    wKeys = () => spec[axis + 'Keys'],
    viewKey = (n) => 'step' + spec.lines[n].stage
  const axisOf = (k) => axes.find((a) => spec[a + 'Keys'].includes(k)) || 'all'
  const primary = () => [...chosen[axis]]
  const primaryGroup = () => (primary().length ? primary()[0] : 'all')
  const route = (n) => filteredRoute(n)
  const idsOf = (n) => (logical ? route(n).ids : [n])
  const rootId = (n) => (n && logical ? spec.lines[n].rid : n)
  const reviewed = (n) => idsOf(n).every((t) => done.has(t))
  const directArt = [...svg.querySelectorAll('[data-direct]')]
  const htm = (s) =>
    String(s)
      .replaceAll('&', '&amp;')
      .replaceAll('<', '&lt;')
      .replaceAll('>', '&gt;')
      .replaceAll('"', '&quot;')
  const expanded = (ns) => [...new Set(ns.map(rootId))]
  const routeTips = {
    partB: 'B · USB power from the black hub after checks. No extra 5 V lead.',
    partC: 'C · PC USB → C USB-C supplies power and data. No 5 V jumper.',
    partA: 'A · PC USB → A native USB-C. Rear 5 V feeds the separate load branches.',
    partD: 'D · Setup USB or external 009 + 010. Remove USB before fitting 009.',
    partStrip: 'A GP14 → strip DIN · 3.3 V data. Blue +5 V and black return use the separate load supply.',
    partProbe: 'Probe · Its own USB cable to the PC. Debug 3V3 stays open.',
  }
  const navLabel = (a, k) =>
    a === 'length' ? sizeText(Number(k) || k) : a === 'state' ? spec.states[k] : spec.groups[k].name
  const directPoints = (n) => (logical ? route(n).points : spec.lines[n].pts)
  const peersOf = (n) =>
    twin?.active
      ? twin.peers(n).filter(included)
      : logical
        ? [
            ...new Set(
              route(n)
                .hubs.flatMap((code) => spec.hubs[code].nums)
                .filter(included),
            ),
          ]
        : []
  const infoOf = (n) =>
    spec.lines[n].state === 'park' ? 'unused' : spec.lines[n].state === 'later' ? 'delayed' : 'fitNow'
  let lengths = []
  const fieldKeys = (a) => (a === 'length' ? lengths : spec[a + 'Keys'].filter((k) => k !== 'all'))
  const byKey = Object.fromEntries(Object.entries(spec.groups).map(([k, g]) => [k, new Set(g.nums)]))
  const member = (a, k, n) =>
    a === 'state' ? infoOf(n) === k : a === 'length' ? String(sizeOf(spec.lines[n])) === k : byKey[k].has(n)
  const activeGlobal = () => globalSearch && !!search.value.trim()
  const matchField = (a, n) => !chosen[a].size || [...chosen[a]].some((k) => member(a, k, n))
  let hideComplete = false
  const ignored = new Set(),
    omitted = new Set()
  const included = (n) => !omitted.has(n)
  const partName = (k) => spec.groups[k].name
  const visibleIds = (ns) => expanded(ns.filter(included))
  const checkedGroup = (k) => {
    const g = spec.groups[k],
      ns = visibleIds(g.nums)
    const left = ns.filter((n) => !reviewed(n)).length
    const out =
      k !== 'all' && (ignored.has(k) || (!ns.length && g.nums.length > 0) || (hideComplete && left === 0))
    return { ns, left, out }
  }
  const listKeys = (a) => spec[a + 'Keys'].filter((k) => !checkedGroup(k).out)
  const adjacentKey = (step) => {
    const ks = wKeys(),
      i = ks.indexOf(group)
    const choices = step < 0 ? ks.slice(0, Math.max(i, 0)).reverse() : ks.slice(i + 1)
    return choices.find((k) => !checkedGroup(k).out)
  }
  const siblingOnly = (r, n) => {
    const bridge = { 66: 'partMic2', 90: 'partHub' }
    if (
      ignored.has(bridge[n]) &&
      (!twin?.active || !twin.modified(n) || [r.a, r.b].every((k) => spec.pins[k].strip))
    )
      return true
    if (ignored.has('partProbe') && [15, 20, 23, 28].includes(n)) return true
    if (ignored.has('partGreen') && [r.a, r.b].some((k) => spec.pins[k].part === 'partDAC')) return true
    return false
  }
  function scanOmitted() {
    omitted.clear()
    if (!ignored.size) return
    const strips = new Map(),
      fixed = spec.hubs
    for (const n of spec.order) {
      const r = spec.lines[n]
      if ([r.a, r.b].some((p) => ignored.has(spec.pins[p].part)) || siblingOnly(r, n)) omitted.add(n)
      for (const p of [r.a, r.b]) {
        const j = spec.pins[p].strip
        if (!j || fixed[j]) continue
        if (!strips.has(j)) strips.set(j, [])
        strips.get(j).push(n)
      }
    }
    for (const ns of strips.values()) {
      if (ns.length === 2 && ns.some((n) => omitted.has(n))) ns.forEach((n) => omitted.add(n))
    }
    for (const n of spec.order) {
      const pair = spec.lines[n].pair
      if (pair && (omitted.has(n) || omitted.has(pair))) {
        omitted.add(n)
        omitted.add(pair)
      }
    }
  }
  function filteredRoute(n) {
    const d = spec.routes[spec.lines[n].rid]
    if (!omitted.size || !d || !d.hubs.length) return d
    const h = spec.hubs[d.hubs[0]]
    if (!h?.nums.some((t) => omitted.has(t))) return d
    const ends = h.contacts.filter((c) => c.n !== n)
    const visible = ends.filter((c) => included(c.n))
    if (!ends.length || d.b !== ends.map((c) => c.text).join(', ')) return d
    return {
      ...d,
      b: visible.map((c) => c.text).join(', ') || d.hubs[0],
      note:
        h.place +
        ' ' +
        d.hubs[0] +
        ' · ' +
        h.contacts
          .filter((c) => included(c.n))
          .map((c) => c.text)
          .join(' · '),
    }
  }
  function applyLists() {
    const hidden = new Set()
    for (const a of axes) {
      let head = '',
        empty = true
      const finish = () => {
        if (head) {
          $('heading-' + head).hidden = empty
          if (head !== 'all') $('choices-' + head).hidden = empty
        }
      }
      for (const key of spec[a + 'Keys']) {
        if (spec.groups[key].heading) {
          finish()
          head = key
          empty = true
        }
        const { ns, left, out } = checkedGroup(key)
        if (out) hidden.add(key)
        else empty = false
        $('row-' + key).hidden = out
        $('opt-' + key).hidden = out
        $('opt-' + key).disabled = out
        if (key !== 'all') $('pick-' + key).hidden = out
        $('score-' + key).textContent = left ? String(left) : ns.length ? '✓' : '–'
        $('score-' + key).title = left + ' of ' + ns.length + ' unchecked'
        $('opt-' + key).textContent = spec.groups[key].name + ' · ' + (left || (ns.length ? '✓' : '–'))
        $('nav-' + key).classList.toggle('stageDone', ns.length > 0 && left === 0)
      }
      finish()
    }
    const keys = listKeys(axis)
    $('backSet').disabled = !adjacentKey(-1)
    $('nextSet').disabled = !adjacentKey(1)
    if (hidden.has(group)) $(axis + 'Menu').value = ''
    $('noGroups').hidden = keys.length > 0
    $('hideComplete').checked = hideComplete
    $('hideLabel').textContent = axis === 'signal' ? 'Hide connected signals' : 'Hide connected groups'
    const count = ignored.size
    $('fhead-ignore').textContent = 'Ignore components' + (count ? ' · ' + count : '')
    $('fhead-ignore').classList.toggle('applied', !!count)
    $('clear-ignore').disabled = !count
    for (const k of spec.ignoreKeys) $('ignore-' + k).checked = ignored.has(k)
    const hiddenDone = [...omitted].filter((n) => done.has(n) && spec.lines[n]?.state !== 'park').length
    $('ignoreHint').textContent = count
      ? omitted.size + ' hidden leads · ' + hiddenDone + ' checks kept'
      : 'Hide leads and exclude them from progress. Checks stay saved.'
    const shownPlan = spec.groups.plan
    if (shownPlan) {
      for (const [id, title, k] of [
        ['now', 'Panel wiring', 'now'],
        ['later', 'Connect later', 'later'],
        ['openEnds', 'Leave open', 'parked'],
      ]) {
        const n = spec.groups[k].nums.filter(included).length
        $(id).textContent = title + ' · ' + n
      }
      const plan = shownPlan.nums.filter(included),
        standard = plan.filter((n) => core.includes(n)).length
      $('summary').textContent =
        standard + ' standard  +  ' + (plan.length - standard) + ' extra  =  ' + plan.length + ' leads'
    }
  }
  function changeVisibility() {
    scanOmitted()
    for (const a of fields) {
      if (!axes.includes(a)) continue
      for (const k of chosen[a]) if (checkedGroup(k).out) chosen[a].delete(k)
    }
    if (spec.groups[group] && checkedGroup(group).out) group = primaryGroup()
    narrow()
  }
  function ignorePart(k, on) {
    if (on) ignored.add(k)
    else ignored.delete(k)
    changeVisibility()
  }
  $('hideComplete').onchange = (e) => {
    hideComplete = e.target.checked
    if (hideComplete) checkedOnly = false
    changeVisibility()
  }
  for (const k of spec.ignoreKeys) $('ignore-' + k).onchange = (e) => ignorePart(k, e.target.checked)
  $('clear-ignore').onclick = () => {
    ignored.clear()
    changeVisibility()
  }
  $('close-ignore').onclick = () => {
    $('facet-ignore').open = false
    $('fhead-ignore').focus()
  }

  function markRows() {
    for (const n of spec.order) {
      const d = route(n),
        r = spec.lines[n],
        tag = d.hubs.length ? 'Shared · ' + d.hubs.join(' + ') : d.ids.length === 2 ? 'Two pins' : r.kind
      let str =
        '<strong>' +
        htm(d.a) +
        '</strong><span class="end">' +
        (d.hubs.length ? '↔ ' : '→ ') +
        htm(d.b) +
        '</span>'
      str +=
        '<span class="routeinfo' +
        (['later', 'park'].includes(r.state) ? ' warning' : '') +
        '">' +
        htm(tag) +
        ' · ' +
        htm(d.label) +
        (d.ids.length > 1 ? ' · ' + d.ids.map(number).join(' + ') : '') +
        '</span>'
      $('route-' + n).innerHTML = str
    }
  }
  function lengthChoices() {
    lengths = [...sizes.map(String), 'Longer', 'Rated lead', 'Existing pair', 'Leave open']
    chosen.length.clear()
    $('fbody-length').innerHTML = lengths
      .map(
        (v, i) =>
          '<label><input id="include-length-' +
          i +
          '" type="checkbox">' +
          niceSize(Number(v) || v) +
          '</label>',
      )
      .join('')
    lengths.forEach(
      (v, i) => ($('include-length-' + i).onchange = (e) => toggleFilter('length', v, e.target.checked)),
    )
  }

  const titleCase = (s) => s[0].toUpperCase() + s.slice(1)
  const defaultStore = store + '.jumperSizes'
  const sizeOf = (r) =>
    ['Rated lead', 'Existing pair', 'Leave open'].includes(r.part)
      ? r.part
      : sizes.find((t) => t >= r.need) || 'Longer'
  const sizeText = (t) => (typeof t === 'number' ? t + ' cm' : t)
  const niceSize = (t) =>
    typeof t !== 'number'
      ? t
      : (sizes.length === 2 ? (t === sizes[0] ? 'Short · ' : 'Long · ') : '') + sizeText(t)
  const available = (ns) =>
    Array.isArray(ns) &&
    ns.length &&
    ns.length <= 6 &&
    ns.every((n) => Number.isFinite(n) && n >= 1 && n <= 250)
  try {
    const ns = JSON.parse(localStorage.getItem(defaultStore))
    if (available(ns)) sizes = ns
  } catch (e) {}
  function setSizes() {
    $('sizes').value = sizes.join(' ')
    $('sizeSummary').textContent = '· ' + sizes.join(' / ') + ' cm'
    lengthChoices()
    for (const n of spec.order) {
      const r = spec.lines[n],
        t = sizeOf(r),
        b = $('stock-' + n)
      b.classList.toggle('other', typeof t !== 'number')
      b.innerHTML =
        (typeof t === 'number' && sizes.length === 2
          ? '<span class="stockLabel">' + (t === sizes[0] ? 'Short' : 'Long') + '</span>'
          : '') +
        (t === 'Leave open'
          ? 'Open'
          : t === 'Existing pair'
            ? 'Fitted'
            : t === 'Rated lead'
              ? 'Rated'
              : t === 'Longer'
                ? 'Check fit'
                : sizeText(t)) +
        '<small>~' +
        r.need +
        ' cm</small>'
      b.title = titleCase(r.sleeve) + ' · ' + r.part + ' · ' + r.run
    }
  }
  function stockRows() {
    const numbers = (wholeList ? spec.order : shown.flatMap(idsOf)).filter(
      (n) => included(n) && (!unchecked || !done.has(n)),
    )
    const pick = numbers.filter((n) => spec.lines[n].state !== 'park')
    const other = ['Rated lead', 'Existing pair', 'Leave open']
    const regular = pick.filter((n) => !other.includes(sizeOf(spec.lines[n])))
    const bins = [...sizes, ...(regular.some((n) => sizeOf(spec.lines[n]) === 'Longer') ? ['Longer'] : [])]
    let html =
      '<table><thead><tr><th>Colour · ends</th>' +
      bins.map((b) => '<th>' + sizeText(b) + '</th>').join('') +
      '<th>Total</th></tr></thead><tbody>'
    const row = (header, ns) =>
      '<tr><th>' +
      header +
      '</th>' +
      bins
        .map((b) => '<td>' + (ns.filter((n) => sizeOf(spec.lines[n]) === b).length || '·') + '</td>')
        .join('') +
      '<td>' +
      ns.length +
      '</td></tr>'
    for (const c of new Set(regular.map((n) => spec.lines[n].sleeve)))
      for (const kind of ['F–F', 'F–M', 'M–M', 'Check ends']) {
        const same = regular.filter((n) => spec.lines[n].sleeve === c && spec.lines[n].part === kind)
        if (!same.length) continue
        const wire = spec.lines[same[0]]
        html += row(
          '<i class="dotkey" style="--tone:' + wire.color + '"></i>' + titleCase(c) + ' · ' + kind,
          same,
        )
      }
    $('stockTable').innerHTML = html + row('Jumpers', regular) + '</tbody></table>'
    $('customCounts').textContent = other
      .map((x) => [x, numbers.filter((n) => spec.lines[n].part === x).length])
      .filter(([_, q]) => q)
      .map(
        ([v, q]) =>
          q +
          ' ' +
          {
            'Rated lead': 'rated wires',
            'Existing pair': 'speaker wires to check',
            'Leave open': 'pins to leave open',
          }[v],
      )
      .join(' · ')
    $('pickScope').setAttribute('aria-pressed', String(!wholeList))
    $('pickFull').setAttribute('aria-pressed', String(wholeList))
  }
  function currentCsv() {
    const quote = (v) => '"' + String(v).replaceAll('"', '""') + '"'
    const fields = [
      [
        'Order',
        'Stage',
        'Category',
        'Wire ID',
        'Colour',
        'Route mm',
        'Allow cm',
        'Pick',
        'Ends / type',
        'Path',
        'From',
        'To',
        'Action',
        'Check',
        'Reviewed',
      ],
    ]
    for (const n of wholeList ? spec.order : shown.flatMap(idsOf)) {
      if (!included(n)) continue
      if ((unchecked && done.has(n)) || (checkedOnly && !done.has(n))) continue
      const r = spec.lines[n]
      fields.push([
        spec.order.indexOf(n) + 1,
        r.stage,
        r.batch,
        number(n),
        r.sleeve,
        r.route,
        r.need,
        sizeText(sizeOf(r)),
        r.part,
        r.run,
        r.start,
        r.end,
        r.kind,
        r.note,
        done.has(n) ? 'yes' : 'no',
      ])
    }
    return fields.map((q) => q.map(quote).join(',')).join('\r\n')
  }
  $('csvDownload').onclick = () => {
    const link = document.createElement('a'),
      url = URL.createObjectURL(new Blob(['\uFEFF', currentCsv()], { type: 'text/csv;charset=utf-8' }))
    link.href = url
    link.download = 'miniMIDI-' + (wholeList ? 'full-wiring' : group) + '.csv'
    link.click()
    setTimeout(() => URL.revokeObjectURL(url), 2000)
  }
  function readChecks(raw) {
    const rows = raw
      .replace(/^\uFEFF/, '')
      .trimEnd()
      .split(/\r?\n/)
    const split = (row) => {
      const parts = row.match(/"(?:[^"]|"")*"/g)
      if (!parts || parts.join(',') !== row)
        throw Error('Use an unedited pick list CSV saved from R9f or R9g.')
      return parts.map((s) => s.slice(1, -1).replaceAll('""', '"'))
    }
    const header = split(rows.shift())
    if (header[3] !== 'Wire ID' || header[10] !== 'From' || header[11] !== 'To' || header[14] !== 'Reviewed')
      throw Error('Select a file saved using Save lead list or Save current list in R9f or R9g.')
    const checks = new Set()
    for (const row of rows) {
      const values = split(row),
        n = Number(values[3]),
        r = twin?.base.lines[n] || spec.lines[n]
      const before = spec.olderMic[n]
      if (before && values.length === 15 && values[10] === before[2] && values[11] === before[3]) continue
      if (
        ([94, 101, 102].includes(n) || (n === 93 && values[11] === 'Level shifter IN')) &&
        values.length === 15
      )
        continue
      if (
        !r ||
        values.length !== 15 ||
        values[10] !== r.start ||
        values[11] !== r.end ||
        !['yes', 'no'].includes(values[14])
      )
        throw Error('The saved wiring does not match this guide. Checks are unchanged.')
      if (values[14] === 'yes') checks.add(n)
    }
    return checks
  }
  $('importCsv').onchange = async (e) => {
    const input = e.target,
      file = input.files[0]
    if (!file) return
    try {
      if (file.size > 500000) throw Error('Choose a single R9f or R9g lead list.')
      const checks = readChecks(await file.text())
      let count = 0
      for (const n of checks)
        if (!done.has(n)) {
          done.add(n)
          count++
        }
      let saved = twin ? twin.save() : true
      if (!twin)
        try {
          localStorage.setItem(store, JSON.stringify([...done]))
        } catch (_) {
          saved = false
        }
      $('checkStatus').textContent =
        'Added ' +
        count +
        ' checked lead' +
        (count === 1 ? '' : 's') +
        '. Existing checks kept.' +
        (saved ? '' : ' Saved for this session only.')
      refresh()
      fit()
    } catch (err) {
      $('checkStatus').textContent = err.message
    } finally {
      input.value = ''
    }
  }

  $('applySizes').onclick = () => {
    const next = [
      ...new Set(
        $('sizes')
          .value.trim()
          .split(/[ ,/]+/)
          .map(Number),
      ),
    ].sort((a, b) => a - b)
    if (!available(next)) {
      $('hintSize').textContent = 'Enter one to six lengths between 1 and 250 cm, separated by spaces.'
      return
    }
    sizes = next
    setSizes()
    $('hintSize').textContent =
      'Updated for ' + sizes.join(', ') + ' cm. Longer means none of these sizes reaches the estimate.'
    try {
      localStorage.setItem(defaultStore, JSON.stringify(sizes))
    } catch (e) {}
    refresh()
    fit()
  }
  $('sizes').onkeydown = (e) => {
    if (e.key === 'Enter') $('applySizes').onclick()
  }
  $('pickScope').onclick = () => {
    wholeList = false
    stockRows()
  }
  $('pickFull').onclick = () => {
    wholeList = true
    stockRows()
  }
  $('inventory').ontoggle = () => {
    if ($('inventory').open) stockRows()
  }
  function setMode() {
    for (const a of axes) {
      const active = a === axis
      $('by' + titleCase(a)).hidden = $(a + 'Menu').hidden = !active
      $(a + 'Menu').value = active && primary().length <= 1 ? group : ''
      $('mode' + titleCase(a)).setAttribute('aria-pressed', String(active))
    }
    const ix = wKeys().indexOf(group)
    $('stageLabel').textContent = activeGlobal()
      ? 'Search · all wires'
      : primary().length > 1
        ? primary().length + ' ' + spec.labels[axis].toLowerCase()
        : (axis === 'stage' && ix >= 0 ? String(ix + 1).padStart(2, '0') + ' · ' : '') +
          spec.groups[group].name
    $('backSet').disabled = ix <= 0
    $('nextSet').disabled = ix === wKeys().length - 1 || ix < 0
    $('connected').setAttribute('aria-pressed', String(checkedOnly))
    $('openOnly').setAttribute('aria-pressed', String(unchecked))
    $('scope').setAttribute('aria-pressed', String(globalSearch))
    $('scope').textContent = globalSearch ? 'Search all' : 'Search here'
    $('scope').title = globalSearch
      ? 'Searching the entire bench. Switch to this view.'
      : 'Searching within these filters. Switch to the entire bench.'
    search.placeholder = globalSearch ? 'Find any pin, hole or wire' : 'Find within this view'
    $('endpoints').setAttribute('aria-pressed', String(logical))
    $('physical').setAttribute('aria-pressed', String(!logical))
    list.classList.toggle('endpointMode', logical)
    $('facet-length').hidden = logical
    $('sizeSummary').hidden = logical
    $('crumbs').replaceChildren()
    let visibleChips = 0
    function chip(text, fn) {
      const btn = document.createElement('button')
      btn.type = 'button'
      btn.textContent = text + ' ×'
      btn.setAttribute('aria-label', 'Remove ' + text)
      btn.onclick = fn
      $('crumbs').append(btn)
      visibleChips++
    }
    for (const a of fields) {
      const chosenHere = chosen[a],
        count = chosenHere.size
      const summary = $('fhead-' + a)
      summary.textContent = spec.labels[a] + (count ? ' · ' + count : '')
      summary.classList.toggle('applied', count > 0)
      $('clear-' + a).disabled = !count
      fieldKeys(a).forEach((k, i) => {
        const on = chosenHere.has(k)
        $('include-' + a + '-' + (a === 'length' ? i : k)).checked = on
        if (axes.includes(a)) $('multi-' + k).checked = on
        if (on && (a !== axis || count > 1)) chip(navLabel(a, k), () => toggleFilter(a, k, false))
      })
    }
    for (const k of ignored) chip('Ignored · ' + partName(k), () => ignorePart(k, false))
    if (activeGlobal())
      chip('Global search', () => {
        search.value = ''
        narrow()
      })
    $('crumbs').hidden = !visibleChips
    $('resetFilters').disabled = !(
      visibleChips ||
      unchecked ||
      checkedOnly ||
      search.value ||
      hideComplete ||
      Object.values(chosen).some((s) => s.size)
    )
  }
  function clearFilters() {
    for (const s of Object.values(chosen)) s.clear()
    search.value = ''
  }
  function remember() {
    if (!axis || group === 'plan' || axis === 'all' || activeGlobal() || !spec.groups[group]?.nums.length)
      return
    memory[axis] = { keys: primary(), wire: selected }
  }
  function setGroup(k) {
    axis = axisOf(k)
    group = k
    if (wKeys().includes(k) && k !== 'all') chosen[axis].add(k)
  }
  function update(k, n = 0) {
    if (twin) twin.resetPainter()
    if (diagram) showDiagram(false)
    manualViews.delete(false)
    group = k
    selected = rootId(n)
    list.scrollTop = 0
    refresh()
    fit()
    const button = $('nav-' + k),
      box = $('by' + titleCase(axis))
    if (button && box) {
      const r = button.getBoundingClientRect(),
        b = box.getBoundingClientRect()
      if (r.top < b.top || r.bottom > b.bottom) box.scrollTop += r.top - b.top - b.height / 2
    }
  }
  function browse(key, n = 0, keep = false) {
    remember()
    clearFilters()
    if (!keep) unchecked = false
    globalSearch = true
    setGroup(key)
    update(key, n)
  }
  function focusGroup(key) {
    const a = axisOf(key)
    if (key === 'all') checkedOnly = false
    if (key === 'all' || a !== axis || activeGlobal()) return browse(key)
    chosen[a].clear()
    chosen[a].add(key)
    update(key)
  }
  function moveBlock(step) {
    const key = adjacentKey(step)
    if (key) focusGroup(key)
  }
  function switchAxis(a) {
    if (a === 'all') {
      checkedOnly = false
      return browse('all')
    }
    if (axis === a && wKeys().includes(group) && !activeGlobal()) return
    const available = listKeys(a)
    const matching =
      selected && available.find((k) => k !== 'sharedAll' && k !== 'sharedBus' && member(a, k, selected))
    const last = memory[a]
      ? { keys: memory[a].keys.filter((k) => available.includes(k)), wire: memory[a].wire }
      : null
    const keys =
      a === 'stage' && last?.keys.length
        ? last.keys
        : matching
          ? [matching]
          : last?.keys.length
            ? last.keys
            : available.length
              ? [available[0]]
              : []
    remember()
    clearFilters()
    unchecked = false
    globalSearch = true
    axis = a
    for (const k of keys) chosen[a].add(k)
    update(keys[0] || 'all', a === 'stage' && last ? last.wire : 0)
  }
  $('backSet').onclick = () => moveBlock(-1)
  $('nextSet').onclick = () => moveBlock(1)
  for (const a of axes) {
    $(a + 'Menu').onchange = () => {
      if ($(a + 'Menu').value) focusGroup($(a + 'Menu').value)
    }
    $('mode' + titleCase(a)).onclick = () => switchAxis(a)
  }
  function narrow() {
    if (twin) twin.resetPainter()
    if (diagram) showDiagram(false)
    manualViews.delete(false)
    selected = 0
    list.scrollTop = 0
    refresh()
    fit()
  }
  function toggleFilter(a, key, on) {
    globalSearch = false
    if (on) chosen[a].add(key)
    else chosen[a].delete(key)
    if (a === axis) group = primaryGroup()
    narrow()
  }
  function closeMenus(except) {
    for (const a of [...fields, 'ignore']) if (except !== a) $('facet-' + a).open = false
  }
  for (const a of [...fields, 'ignore']) {
    const box = $('facet-' + a)
    box.ontoggle = () => {
      if (!box.open) return
      closeMenus(a)
      const pop = box.querySelector('.pop')
      pop.style.removeProperty('--offset')
      const r = pop.getBoundingClientRect(),
        offset = Math.max(9 - r.left, Math.min(0, window.innerWidth - 10 - r.right))
      pop.style.setProperty('--offset', offset + 'px')
    }
    if (a === 'ignore') continue
    $('clear-' + a).onclick = () => {
      chosen[a].clear()
      if (a === axis) group = 'all'
      narrow()
    }
    $('close-' + a).onclick = () => {
      box.open = false
      $('fhead-' + a).focus()
    }
    if (a !== 'length')
      for (const k of fieldKeys(a)) {
        $('include-' + a + '-' + k).onchange = (e) => toggleFilter(a, k, e.target.checked)
        if (axes.includes(a)) $('multi-' + k).onchange = (e) => toggleFilter(a, k, e.target.checked)
      }
  }
  document.addEventListener('click', (e) => {
    if (!e.target.closest('.facet')) closeMenus()
  })
  document.addEventListener('keydown', (e) => {
    if (e.key === 'Escape') closeMenus()
  })
  $('openOnly').onclick = () => {
    checkedOnly = false
    unchecked = !unchecked
    narrow()
  }
  $('connected').onclick = () => {
    unchecked = false
    checkedOnly = !checkedOnly
    if (checkedOnly) hideComplete = false
    narrow()
  }
  $('allConnected').onclick = () => {
    unchecked = false
    checkedOnly = true
    hideComplete = false
    browse('all')
  }
  $('resetFilters').onclick = () => {
    checkedOnly = false
    unchecked = false
    hideComplete = false
    ignored.clear()
    clearFilters()
    globalSearch = true
    group = 'all'
    narrow()
  }
  $('scope').onclick = () => {
    globalSearch = !globalSearch
    narrow()
  }
  function showKind(toLogical) {
    if (twin?.active) return twin.mode(false, toLogical)
    if (logical === toLogical) return
    logical = toLogical
    chosen.length.clear()
    let n = rootId(selected)
    if (!logical && n && unchecked && done.has(n)) n = spec.lines[n].pair || 0
    update(group, n)
  }
  $('endpoints').onclick = () => showKind(true)
  $('physical').onclick = () => showKind(false)
  function focusFirst() {
    checkedOnly = false
    const n =
      spec.fitIds.find((n) => included(n) && !done.has(n)) ||
      spec.order.find((n) => included(n) && !done.has(n))
    if (n) browse(viewKey(n), n, true)
  }
  $('resume').onclick = focusFirst
  function record(n, ok) {
    if (twin) twin.track()
    for (const t of idsOf(n))
      if (ok) done.add(t)
      else done.delete(t)
    if (twin) twin.save()
    else
      try {
        localStorage.setItem(store, JSON.stringify([...done]))
      } catch (e) {
        $('doneCount').title = 'Session only'
      }
  }
  function advance() {
    if (!shown.length) return
    if (checkedOnly) {
      cycle(1)
      return
    }
    if (!selected) {
      select(shown.find((n) => !reviewed(n)) || shown[0])
      return
    }
    const id = selected
    record(id, true)
    const rest = shown.slice(shown.indexOf(id) + 1).concat(shown.slice(0, shown.indexOf(id)))
    const target = rest.find((n) => !reviewed(n))
    if (target) {
      select(target)
      return
    }
    const keys = wKeys(),
      idx = keys.indexOf(group)
    if (
      idx >= 0 &&
      ['stage', 'colour'].includes(axis) &&
      primary().length === 1 &&
      !fields.some((a) => a !== axis && chosen[a].size) &&
      !search.value
    ) {
      for (const key of keys.slice(idx + 1)) {
        const n = spec.groups[key].nums.find((n) => included(n) && !done.has(n))
        if (n) {
          browse(key, n, true)
          return
        }
      }
    }
    select(0)
  }
  $('advance').onclick = advance
  function updateProgress() {
    applyLists()
    const relevant = visibleIds(spec.fitIds),
      w = relevant.filter(reviewed).length
    $('globalCount').textContent =
      w + ' / ' + relevant.length + (logical ? ' connections' : ' leads') + ' checked'
    $('progressBar').max = relevant.length
    $('progressBar').value = w
    $('resume').disabled = spec.order.every((n) => !included(n) || done.has(n))
    $('doneCount').textContent = shown.filter(reviewed).length + ' / ' + shown.length + ' checked here'
    $('tick').disabled = !selected
    $('tick').textContent = selected && reviewed(selected) ? 'Undo' : 'Check'
    $('advance').disabled = !shown.length
    $('advance').textContent = !selected
      ? 'Start here'
      : reviewed(selected)
        ? 'Next unchecked'
        : 'Check + next'
    if (checkedOnly) $('advance').textContent = 'Next connected'
    for (const item of items) {
      const n = Number(item.dataset.row)
      item.classList.toggle('finished', reviewed(n))
      item.querySelector('.code').textContent = number(n)
      $('flag-' + n).textContent = reviewed(n) ? '✓ ' : idsOf(n).some((t) => done.has(t)) ? '½ ' : ''
    }
    if ($('inventory').open) stockRows()
  }

  function sizeDisplay(r) {
    const box = $('pickBox')
    box.hidden = !r
    if (!r) return
    if (twin?.active && twin.modified(selected)) {
      box.innerHTML =
        '<i class="dotkey" style="display:inline-block;margin-right:6px;--tone:' +
        r.color +
        '"></i>' +
        htm(titleCase(r.sleeve)) +
        ' · ' +
        htm(r.kind) +
        '<small>' +
        htm(r.run) +
        '</small>'
      return
    }
    const t = sizeOf(r),
      txt = t === 'Longer' ? 'Check reach' : niceSize(t)
    const main =
      t === 'Leave open'
        ? 'No jumper · leave open'
        : t === 'Existing pair'
          ? 'Check existing pair'
          : t === 'Rated lead'
            ? 'Rated wire · allow ' + r.need + ' cm'
            : txt + ' · ' + r.part
    box.innerHTML =
      '<i class="dotkey" style="display:inline-block;margin-right:6px;--tone:' +
      r.color +
      '"></i>' +
      titleCase(r.sleeve) +
      ' · ' +
      main +
      '<small>' +
      (r.state === 'park' ? 'Future route only' : r.run) +
      ' · ~' +
      r.need +
      ' cm incl. slack' +
      (t === 'Longer'
        ? ' · Direct span ' +
          r.direct +
          ' cm. ' +
          (r.run.startsWith('Probe to D') && sizes.at(-1) > r.direct
            ? 'Try ' + sizes.at(-1) + ' cm only if it reaches without tension.'
            : 'Use a longer lead.')
        : '') +
      '</small>'
  }
  markRows()
  setSizes()
  const searchIndex = {}
  const norm = (s) =>
    s
      .toLowerCase()
      .replace(/gray/g, 'grey')
      .replace(/²/g, '2')
      .replace(/−/g, '-')
      .replace(/\bgp\s+(\d+)/gi, 'gp$1')
      .trim()
  function rebuildSearch() {
    for (const n of spec.order) {
      const r = spec.lines[n],
        d = spec.routes[spec.lines[n].rid]
      searchIndex[n] = norm(
        [
          number(n),
          spec.pins[r.a]?.address,
          spec.pins[r.b]?.address,
          r.note,
          r.together,
          r.tag,
          r.kind,
          r.start,
          r.end,
          r.sleeve,
          r.coord,
          r.batch,
          d.label,
          d.a,
          d.b,
          d.hubs.join(' '),
          spec.groups[r.group].name,
          ...spec.componentKeys.filter((k) => member('component', k, n)).map((k) => spec.groups[k].name),
        ].join(' '),
      )
    }
  }
  rebuildSearch()
  function resultNumbers() {
    const global = activeGlobal(),
      needle = norm(search.value),
      p = primary()
    const base = global ? spec.order : p.length > 1 ? spec.order : spec.groups[group].nums
    const constrained = fields.filter(
      (a) => chosen[a].size && (a !== axis || p.length > 1 || group === 'all'),
    )
    return expanded(base).filter((n) => {
      if (checkedOnly && (spec.lines[n].state === 'park' || !reviewed(n))) return false
      if (unchecked && reviewed(n)) return false
      if (!included(n)) return false
      if (needle) {
        if (/^(?:[abcd] |probe )?gp[0-9]+$/.test(needle)) {
          const pins = logical
            ? [route(n).origin, route(n).destination]
            : [spec.lines[n].start, spec.lines[n].end]
          if (!pins.some((pin) => (' ' + norm(pin) + ' ').includes(' ' + needle + ' '))) return false
        } else if (/^#?[0-9]{3}$/.test(needle)) {
          if (!idsOf(n).includes(Number(needle.replace('#', '')))) return false
        } else if (!idsOf(n).some((t) => (twin?.active ? twin.index[t] : searchIndex[t]).includes(needle)))
          return false
      }
      return global || constrained.every((a) => idsOf(n).some((t) => matchField(a, t)))
    })
  }
  function showHints(d, panel) {
    const box = $('routeHint')
    box.replaceChildren()
    box.hidden = true
    function add(text, k) {
      const child = document.createElement(k ? 'button' : 'span')
      child.textContent = text
      if (k) {
        child.type = 'button'
        child.onclick = () => browse(k)
      }
      box.append(child)
      box.hidden = false
    }
    if (d && logical) {
      if (d.hubs.length) {
        for (const code of d.hubs) {
          const h = spec.hubs[code]
          add('Shared · ' + h.place + ' ' + code + ' · ' + h.name + ' ↗', 'join' + code)
          add(
            h.contacts
              .filter((c) => included(c.n))
              .map((c) => c.text)
              .join('  ·  '),
          )
        }
      } else if (d.ids.length === 2)
        add(
          'Two pins · Direct or any spare isolated strip. Checking this connection covers ' +
            d.ids.map(number).join(' + ') +
            '.',
        )
    } else if (!d && !activeGlobal() && primary().length <= 1) {
      if (routeTips[group]) add(routeTips[group])
      if (group.startsWith('join')) {
        const h = spec.hubs[group.slice(4)]
        add(
          h.contacts
            .filter((c) => included(c.n))
            .map((c) => c.text)
            .join('  ·  '),
        )
      }
    }
  }
  function refresh() {
    scanOmitted()
    const token = [...omitted].join(',')
    if (!twin?.active && markRows.token !== token) {
      markRows()
      markRows.token = token
    }
    const panel = spec.groups[group]
    setMode()
    shown = resultNumbers()
    const matches = new Set(shown)
    if (!matches.has(selected)) selected = 0
    for (const item of items) {
      const n = +item.dataset.row
      item.hidden = !matches.has(n)
      $('route-' + n).hidden = !logical
      $('stock-' + n).hidden = logical
      item.setAttribute('aria-pressed', String(n === selected))
    }
    const layout = shown.join(',')
    if (cache !== layout) {
      cache = layout
      for (const n of shown) list.append($('wire-' + n))
    }
    const visible = new Set(selected ? [selected] : shown)
    if (selected) {
      if (!logical && !twin?.active && spec.lines[selected].pair) visible.add(spec.lines[selected].pair)
      for (const n of peersOf(selected)) if (included(n)) visible.add(n)
    }
    if (twin) twin.draw(visible)
    const showLine = (elem, n, on) => {
      if (twin?.drawn(n)) on = false
      elem.style.display = on ? '' : 'none'
      elem.style.opacity = selected && n !== selected ? (logical ? '.42' : '.28') : '1'
      elem.style.pointerEvents = selected && n !== selected ? 'none' : ''
    }
    for (const elem of lineArt) {
      const n = +elem.dataset.step
      showLine(elem, n, visible.has(n) && (!logical || !spec.lines[n].pair))
    }
    for (const elem of directArt) {
      const n = +elem.dataset.direct
      showLine(elem, n, logical && visible.has(n))
    }
    for (const elem of svg.querySelectorAll('[data-layer]'))
      elem.style.display = [...visible].some((n) => elem.dataset.layer.includes(spec.lines[n].group))
        ? ''
        : 'none'
    for (const chip of filters) {
      const key = chip.dataset.circuit
      chip.setAttribute(
        'aria-pressed',
        String(!activeGlobal() && (chosen[axis].has(key) || (key === group && primary().length === 0))),
      )
    }
    for (const [id, g] of [
      ['showPlan', 'plan'],
      ['onlyExtras', 'delta'],
      ['stackOnly', 'stack'],
      ['now', 'now'],
      ['later', 'later'],
      ['openEnds', 'parked'],
    ])
      $(id).setAttribute('aria-pressed', String(group === g))
    const o = spec.lines[selected],
      d = o && route(selected),
      multi = primary().length > 1
    const title = activeGlobal()
      ? 'Search results'
      : multi
        ? primary()
            .map((k) => spec.groups[k].name)
            .slice(0, 3)
            .join(' + ') + (primary().length > 3 ? ' + ' + (primary().length - 3) + ' more' : '')
        : panel.title
    const label = activeGlobal() ? 'All wires' : multi ? 'Selection' : panel.name
    $('kind').textContent = o
      ? logical
        ? d.ids.map(number).join(' + ') + '  /  ' + d.label + ' · ' + d.kind
        : number(selected) + '  /  ' + o.tag + ' · ' + o.kind
      : label + '  /  ' + shown.length + (logical ? ' connections' : ' leads')
    $('lineName').textContent = o ? (logical ? d.a + (d.hubs.length ? ' ↔ ' : ' → ') + d.b : o.title) : title
    $('coords').textContent = o
      ? 'Ends  ' +
        (logical && o.pair
          ? [o.coord.split('→')[0].trim(), spec.lines[o.pair].coord.split('→').at(-1).trim()].join(' → ')
          : o.coord)
      : ''
    $('coords').hidden = !o
    const activeWires = shown.filter((n) => spec.lines[n].state !== 'park').length
    const wiringOverview =
      !o &&
      !diagram &&
      unchecked &&
      !activeGlobal() &&
      group === 'all' &&
      !Object.values(chosen).some((set) => set.size)
    if (wiringOverview) {
      $('kind').textContent = logical ? 'Unchecked connections' : 'Unchecked leads'
      $('lineName').textContent =
        activeWires +
        ' to connect' +
        (shown.length > activeWires ? ' · ' + (shown.length - activeWires) + ' stay open' : '')
    }
    const summary = activeGlobal()
      ? 'Clear search to return to your view.'
      : multi
        ? 'Any selection in a filter matches. Other filters narrow the results.'
        : logical && group === 'step1'
          ? 'Ground first. P1 → B, P2 → A, P4 → C. Each SWCLK and SWDIO pair is independent. Leave debug 3V3 open.'
          : logical && group === 'all'
            ? 'Two-pin paths show real endpoints. Shared strips keep each group together. Dashed reserved contacts stay open.'
            : panel.note
    $('note').textContent = diagram
      ? spec.diagrams[diagram].desc
      : o
        ? logical
          ? d.note
          : o.note
        : !shown.length
          ? ignored.size
            ? 'No matches in this view. Click an Ignored chip to restore its leads.'
            : 'No matches. Clear filters or choose All wires.'
          : summary
    if (wiringOverview)
      $('note').textContent =
        'Use the list to trace a signal. Green rings show connected pins. A dashed line marks a pin to leave open.'
    showHints(diagram ? null : d, panel)
    if (twin?.active) twin.info(o)
    if (diagram) $('routeHint').hidden = true
    $('showGroup').disabled = !o
    $('showGroup').textContent = 'Overview'
    $('empty').hidden = shown.length > 0
    $('previous').disabled = $('next').disabled = !shown.length
    if (o) {
      const row = $('wire-' + selected),
        y = row.getBoundingClientRect(),
        scroll = list.getBoundingClientRect()
      if (y.top < scroll.top || y.bottom > scroll.bottom)
        list.scrollTop += y.top - scroll.top - (scroll.height - y.height) * 0.48
    }
    for (const el of document.querySelectorAll('[data-go]'))
      el.classList.toggle('focused', rootId(+el.dataset.go) === selected)
    mark(o && logical ? { pts: d.points, color: o.color } : o)
    sizeDisplay(logical ? null : o)
    updateProgress()
    if (twin) twin.after()
  }
  function select(n) {
    if (twin) twin.resetPainter()
    if (diagram) showDiagram(false)
    selected = rootId(n)
    refresh()
    if (!manualViews.has(diagram)) fit()
  }
  function cycle(step) {
    if (!shown.length) return
    const start = selected ? shown.indexOf(selected) : step > 0 ? -1 : 0
    select(shown[(start + step + shown.length) % shown.length])
  }
  filters.forEach((b) => (b.onclick = () => focusGroup(b.dataset.circuit)))
  function toggleWire(n, event) {
    if (twin?.selectPaintRow(n, event)) return
    select(selected === rootId(n) ? 0 : n)
  }
  items.forEach((b) => (b.onclick = (event) => toggleWire(+b.dataset.row, event)))
  search.ariaLabel = 'Search pins, holes or wire IDs'
  search.oninput = () => narrow()
  $('showGroup').onclick = () => select(0)
  $('previous').onclick = () => cycle(-1)
  $('next').onclick = () => cycle(1)
  $('tick').onclick = () => {
    if (!selected) return
    record(selected, !reviewed(selected))
    refresh()
    if (!selected) fit()
  }
  for (const el of document.querySelectorAll('[data-jump]'))
    el.onclick = () => {
      if (twin?.pinMode) twin.switchPins(false)
      browse(el.dataset.jump)
      $('rig').scrollIntoView({ block: 'start' })
      svg.focus({ preventScroll: true })
    }

  $('boards').onclick = () => moveTo(diagram ? spec.diagrams[diagram].crop : boards)
  $('fit').onclick = fit
  $('wide').onclick = () => moveTo(diagram ? [0, 0, ...spec.diagrams[diagram].size] : frame)
  $('in').onclick = () => zoom(0.68)
  $('out').onclick = () => zoom(1 / 0.68)
  $('topview').onclick = () => showDiagram(diagram === 'top' ? false : 'top')
  $('cables').onclick = () => showDiagram(diagram === 'leads' ? false : 'leads')
  function showDiagram(which) {
    $('topview').setAttribute('aria-pressed', String(which === 'top'))
    $('cables').setAttribute('aria-pressed', String(which === 'leads'))
    diagram = which
    $('diagram').setAttribute('aria-pressed', String(!!diagram))
    $('diagram').textContent = diagram ? 'Drawing' : 'Diagrams'
    $('diagramPick').hidden = !diagram
    if (diagram) $('diagramPick').value = diagram
    for (const code in spec.diagrams) $('diagram-' + code).style.display = diagram === code ? '' : 'none'
    $('schematic').style.display = diagram ? 'none' : ''
    $('wide').textContent = diagram && diagram !== 'leads' && diagram !== 'top' ? 'Full diagram' : 'Full rig'
    $('boards').textContent = diagram && diagram !== 'leads' && diagram !== 'top' ? 'Header' : 'Boards'
    refresh()
    if (manualViews.has(diagram)) setBox(manualViews.get(diagram))
    else fit()
  }
  $('diagram').onclick = () => showDiagram(diagram ? false : spec.lines[selected]?.pic || 'top')
  $('diagram').textContent = 'Diagrams'
  $('diagramPick').onchange = () => showDiagram($('diagramPick').value)
  for (const el of document.querySelectorAll('[data-go]')) {
    el.addEventListener('click', () => {
      if (twin?.active) twin.mode(false, true)
      if (twin?.pinMode) twin.switchPins(false)
      let n = +el.dataset.go
      checkedOnly = false
      unchecked = false
      browse(viewKey(n), n)
      $('rig').scrollIntoView({ block: 'start' })
      svg.focus({ preventScroll: true })
    })
  }
  if ($('benchSeed')?.content) {
    twin = makeTwin()
    twin.init()
  }
  function makeTwin() {
    // Keep base lead IDs stable across local backups and edits.
    const spares = [111, 112, 113, 114, 115, 116, 117, 118]
    const pins = spec.pins,
      palette = spec.palette
    const base = {
      lines: spec.lines,
      order: spec.order,
      fitIds: spec.fitIds,
      groups: spec.groups,
      rows: [...items],
      shades: spec.shades,
    }
    const rawSeed = $('benchSeed').content.textContent
    // Edited HTML copies should keep their own state, even on the same origin.
    const fileId = JSON.parse(rawSeed).seed
    const db = 'minimidi.explorer.r9.wired.v1' + (/^file-\d+$/.test(fileId) ? '.' + fileId : '')
    const banks = Object.keys(spec.banks),
      pinKeys = Object.keys(pins)
    const bag = (f) => Object.fromEntries(f)
    const allowed = (obj, key) => Object.prototype.hasOwnProperty.call(obj, key)
    const bankKeys = bag(banks.map((b) => [b, pinKeys.filter((k) => pins[k].bank === b)]))
    const strips = {}
    for (const k of pinKeys) {
      const p = pins[k]
      if (p.strip) (strips[p.strip] ??= []).push(k)
    }
    for (const s in strips) strips[s].sort((a, b) => pins[a].hole - pins[b].hole)
    const bankName = (k) => spec.banks[pins[k].bank],
      label = (k) => pins[k]?.label || '',
      strip = (k) => pins[k]?.strip || ''
    const ends = (r) => [r.a, r.b],
      joins = (r) => [...new Set(ends(r).map(strip).filter(Boolean))]
    const tone = (s) => palette[s] || s,
      plain = (t, len) => (typeof t === 'string' ? t.trim().slice(0, len) : '')
    const exact = (a, b) => a.a === b.a && a.b === b.b
    const assert = (test, msg) => {
      if (!test) throw Error(msg)
    }
    const toRow = (r, n) => ({
      a: r.a,
      b: r.b,
      sleeve: r.sleeve,
      name: r.name || '',
      note: r.memo || '',
      stage: r.stage,
      signal: r.sig || sigOf(n),
    })
    const sigOf = (n) => spec.signalKeys.find((k) => base.groups[k].nums.includes(n)) || ''
    const original = (n) => (base.lines[n] ? toRow(base.lines[n], n) : null)
    const displays = (k) => label(k).replace(/ \[.*?\]$/, '')
    let pinEnds = {},
      padMarks = {}
    let amber = true,
      green = true,
      edits = {},
      active = false,
      auto = false,
      last = '',
      origin = '',
      seedId = '',
      emptyStorage = false
    let occupied = {},
      joints = {},
      index = {},
      nextId = 1001,
      undo = [],
      loading = false,
      rawPrevious = '',
      locked = false
    const changed = (n) => allowed(edits, n),
      get = (n) => (changed(n) ? edits[n] : original(n))
    const ids = () =>
      base.order.concat(
        Object.keys(edits)
          .map(Number)
          .filter((n) => n > 1000 && edits[n]),
      )
    const actualIds = () => ids().filter((n) => get(n))
    const backed = (n) => base.lines[n] || {}
    const stageName = (n) => base.groups['step' + n]?.name || 'Extra'
    const status = (msg, warning = false) => {
      $('saveState').textContent = msg
      $('saveState').dataset.warn = warning ? 'yes' : 'no'
    }
    const track = () => {
      undo.push(pack())
      if (undo.length > 48) undo.shift()
      $('undoWire').disabled = false
    }
    const viewOf = () => ({
      showTraces,
      ...(pinView ? { pinsOnly: true } : {}),
      ...(pinView && pinArea !== 'Panel' ? { pinArea } : {}),
      ...(pinView && tapped ? { spot: tapped } : {}),
      hideComplete,
      ignored: [...ignored],
      amber,
      green,
      active,
      logical,
      axis,
      group,
      keys: bag(fields.map((a) => [a, [...chosen[a]]])),
      checkedOnly,
      unchecked,
      selected,
      query: search.value,
      globalSearch,
      added: [...added],
    })
    function packHoles() {
      const marks = mergedHoles()
      return Object.keys(marks).length ? { holeColours: marks } : {}
    }
    const pack = () => ({
      format: 'miniMIDI-wiring',
      version: 1,
      plan: 'R9j',
      seed: seedId,
      benchReport: report,
      ...(Object.keys(handReview).length ? { handReview } : {}),
      ...(confirmedEnds.length ? { confirmedEnds } : {}),
      ...bandState(),
      ...(Object.keys(padMarks).length ? { padColours: padMarks } : {}),
      ...packHoles(),
      ...(Object.keys(pinEnds).length ? { pinEnds } : {}),
      checked: [...done],
      edits,
      nextId,
      sizes,
      view: viewOf(),
      pins: bag(
        [...new Set([...done, ...Object.keys(edits).map(Number)])]
          .filter((n) => base.lines[n])
          .map((n) => [n, ends(base.lines[n])]),
      ),
    })
    function save() {
      if (!auto || loading) return false
      const state = JSON.stringify(pack())
      if (state === last) return !locked && !emptyStorage
      if (locked) {
        status('A newer copy is open. Save a backup of this tab before reloading.', true)
        return false
      }
      try {
        const current = localStorage.getItem(db)
        if (current && current !== rawPrevious) {
          locked = true
          status('A different tab saved changes. Back up this tab before reloading.', true)
          return false
        }
        if (rawPrevious && rawPrevious !== state) localStorage.setItem(db + '.previous', rawPrevious)
        localStorage.setItem(db, state)
        rawPrevious = state
        last = state
        status((origin ? origin + ' · ' : '') + 'Autosaved here · ' + done.size + ' checked leads.')
        return true
      } catch (e) {
        emptyStorage = true
        status('Session only · ' + done.size + ' checked leads. Save a backup before closing.', true)
        return false
      }
    }
    function checkRow(p, n) {
      if (p === null && base.lines[n]) return null
      assert(
        p && typeof p === 'object' && allowed(pins, p.a) && allowed(pins, p.b) && p.a !== p.b,
        'Unknown or identical endpoints on ' + number(n) + '.',
      )
      assert(
        typeof p.sleeve === 'string' && (allowed(palette, p.sleeve) || /^#[0-9a-f]{6}$/i.test(p.sleeve)),
        'Unknown colour on ' + number(n) + '.',
      )
      assert(
        Number.isInteger(p.stage) &&
          p.stage >= 1 &&
          p.stage <= 16 &&
          (!p.signal || spec.signalKeys.includes(p.signal)),
        'Unknown step or signal on ' + number(n) + '.',
      )
      const extra = {}
      if (p.fitted === true) extra.fitted = true
      for (const [k, c] of Object.entries(p.tip || {})) {
        assert(allowed(pins, k) && pins[k].address && realShade(c), 'Unknown cable end or colour.')
        if (ends(p).includes(k)) (extra.tip ??= {})[k] = c
      }
      return {
        a: p.a,
        b: p.b,
        sleeve: p.sleeve,
        name: plain(p.name, 80),
        note: plain(p.note, 360),
        stage: p.stage,
        signal: p.signal || '',
        ...extra,
      }
    }
    function upgrade(d) {
      if (d.plan === 'R9j') return d
      d = priorStereo(d)
      const checks = new Set(d.checked),
        pins = { ...d.pins }
      for (const n of [79, 80, 81, 82, 104, 105, 61, 73, 77, 85, 63, 64, 65, 66, 68, 103, 141, 149]) {
        if (checks.has(n)) continue
        if (allowed(d.edits, n) && (!d.edits[n] || !exact(d.edits[n], base.lines[n]))) continue
        if (!allowed(pins, n)) pins[n] = ends(base.lines[n])
        checks.add(n)
      }
      const view = { ...d.view, hideComplete: !d.view?.checkedOnly, ignored: ['partDAC'] }
      return { ...d, pins, checked: [...checks], view, plan: 'R9j' }
    }
    function priorStereo(d) {
      if (d.plan === 'R9i') return d
      const aliases = {
        sigIRQ: 'sigGP26',
        sigPanic: 'sigGP28',
        sigCclk: 'sigL02',
        sigCws: 'sigL04',
        sigMic1: 'sigMicData',
        sigMic2: 'sigMicData',
        sigV3C: 'sigV3A',
        joinR16: 'joinL12',
      }
      const mapped = (k) => (typeof k === 'string' && allowed(aliases, k) ? aliases[k] : k)
      const edits = { ...d.edits },
        pins = { ...d.pins },
        checks = new Set(d.checked),
        view = { ...d.view }
      for (const [id, prev] of Object.entries(spec.olderMic)) {
        const n = Number(id),
          wire = base.lines[n]
        if (!checks.has(n) && !allowed(edits, n)) continue
        if (!Array.isArray(pins[n]) || JSON.stringify(pins[n]) !== JSON.stringify(prev.slice(0, 2))) continue
        if (wire && edits[n] && exact(edits[n], wire)) {
          pins[n] = ends(wire)
          edits[n] = { ...edits[n], signal: sigOf(n) }
        } else {
          checks.delete(n)
          delete edits[n]
          delete pins[n]
        }
      }
      for (const [id, p] of Object.entries(edits)) if (p) edits[id] = { ...p, signal: mapped(p.signal) }
      for (const n of spares) {
        if (allowed(edits, n) && (!edits[n] || !exact(edits[n], base.lines[n]))) continue
        if (!checks.has(n) && !allowed(edits, n)) pins[n] = ends(base.lines[n])
        checks.add(n)
      }
      view.group = mapped(view.group)
      if (view.keys)
        for (const k of Object.keys(view.keys))
          if (Array.isArray(view.keys[k])) view.keys[k] = view.keys[k].map(mapped)
      return { ...d, checked: [...checks], edits, pins, view, plan: 'R9i' }
    }
    function decode(d) {
      assert(
        d &&
          d.format === 'miniMIDI-wiring' &&
          d.version === 1 &&
          Array.isArray(d.checked) &&
          d.edits &&
          typeof d.edits === 'object' &&
          !Array.isArray(d.edits) &&
          d.pins,
        'Open a miniMIDI bench backup or a lead list CSV.',
      )
      d = upgrade(d)
      const valid = (n) => Number.isInteger(n) && (!!base.lines[n] || (n >= 1001 && n <= 99999))
      const changes = {}
      for (const [id, r] of Object.entries(d.edits)) {
        const n = Number(id)
        assert(valid(n) && String(n) === id, 'Unrecognised cable ID.')
        changes[n] = checkRow(r, n)
      }
      assert(Object.keys(changes).length <= 3000 && d.checked.length <= 3200, 'Backup is too large.')
      for (const n of [...d.checked, ...Object.keys(changes).map(Number)]) {
        assert(valid(n) && (base.lines[n] || changes[n]), 'Unknown checked wire.')
        if (base.lines[n])
          assert(
            JSON.stringify(ends(base.lines[n])) === JSON.stringify(d.pins[n]),
            'The reference pins on ' + number(n) + ' changed. Your bench is unchanged.',
          )
      }
      const endsSeen = {}
      for (const [k, c] of Object.entries(d.pinEnds || {})) {
        assert(allowed(pins, k) && typeof c === 'string' && allowed(palette, c), 'Unrecognised single pin.')
        endsSeen[k] = c
      }
      const padColours = {}
      for (const [k, c] of Object.entries(d.padColours || {})) {
        assert(
          allowed(pins, k) &&
            !pins[k].strip &&
            !pins[k].address &&
            typeof c === 'string' &&
            (c === 'open' || realShade(c)),
          'Unknown pad or colour.',
        )
        padColours[k] = c
      }
      const holeColours = {}
      for (const [addr, c] of Object.entries(d.holeColours || {})) {
        assert(
          allowed(addressKeys, addr) &&
            typeof c === 'string' &&
            (c === 'open' || allowed(palette, c) || /^#[0-9a-f]{6}$/i.test(c)),
          'Unknown breadboard hole or colour.',
        )
        holeColours[addr] = c
      }
      return {
        handReview: readHandReview(d.handReview),
        confirmedEnds: readEndPairs(d.confirmedEnds),
        ...validBands(d, changes),
        padColours,
        holeColours,
        pinEnds: endsSeen,
        checked: [...new Set(d.checked)],
        edits: changes,
        sizes: available(d.sizes) ? d.sizes : sizes,
        nextId: Math.max(
          Number.isInteger(d.nextId) && d.nextId < 100000 ? d.nextId : 1001,
          1001,
          ...Object.keys(changes).map((n) => Number(n) + 1),
        ),
        view: d.view && typeof d.view === 'object' ? d.view : {},
        seed: plain(d.seed, 80),
      }
    }
    function use(d) {
      closeTarget()
      handReview = d.handReview || {}
      confirmedEnds = d.confirmedEnds || []
      bands = d.stripLabels || {}
      detached = d.untraced || {}
      padMarks = d.padColours || {}
      holeMarks = d.holeColours || {}
      pinEnds = d.pinEnds || {}
      edits = d.edits
      nextId = d.nextId
      sizes = d.sizes
      seedId = d.seed
      done.clear()
      for (const n of d.checked) done.add(n)
      holeMarks = { ...holeMarks }
      for (const k of cableSeats().keys()) delete holeMarks[pins[k].address]
      if (Array.isArray(d.view.added)) {
        added.clear()
        for (const k of d.view.added) if (extras.some((b) => b.dataset.extra === k)) added.add(k)
      }
    }
    let initial
    function init() {
      let seed = null
      try {
        if (rawSeed.trim()) seed = decode(JSON.parse(rawSeed))
      } catch (e) {
        status(e.message, true)
      }

      try {
        rawPrevious = localStorage.getItem(db) || ''
        if (rawPrevious) {
          initial = decode(JSON.parse(rawPrevious))
          origin = 'Restored here'
        }
      } catch (e) {
        if (rawPrevious) {
          locked = true
          status('Existing backup could not be read. Its data is protected.', true)
        }
      }
      if (!initial && seed) {
        initial = seed
        origin = initial.seed === 'r9-wired-v1' ? 'R9 panel' : 'Local copy'
      }
      if (initial) {
        use(initial)
      } else if (done.size) origin = 'Found earlier checks'
      bind()
    }
    function start() {
      if (initial) restore(initial.view)
      else refresh()
      auto = true
      save()
    }
    function restore(v) {
      loading = true
      showTraces = !!v.showTraces
      clearFilters()
      diagram && showDiagram(false)
      ignored.clear()
      if (Array.isArray(v.ignored))
        for (const id of v.ignored) if (spec.ignoreKeys.includes(id)) ignored.add(id)
      hideComplete = !!v.hideComplete
      if (active) mount(false)
      selected = 0
      group = 'all'
      logical = true
      configure('step1')
      mount(!!v.active)
      logical = !active && v.logical !== false
      amber = v.amber !== false
      green = v.green !== false
      checkedOnly = !!v.checkedOnly
      unchecked = !checkedOnly && !!v.unchecked
      globalSearch = v.globalSearch !== false
      axis = axes.includes(v.axis) ? v.axis : 'all'
      clearFilters()
      search.value = plain(v.query, 160)
      for (const a of fields)
        if (Array.isArray(v.keys?.[a]))
          for (const k of v.keys[a]) if (fieldKeys(a).includes(k)) chosen[a].add(k)
      group = typeof v.group === 'string' && allowed(spec.groups, v.group) ? v.group : 'all'
      const n = Number.isInteger(v.selected) && spec.order.includes(v.selected) ? v.selected : 0
      if (!v.pinsOnly && pinView) switchPins(false, false)
      pinArea = typeof v.pinArea === 'string' && allowed(areas, v.pinArea) ? v.pinArea : 'Panel'
      tapped =
        spots.has(v.spot) && (pinArea === 'Green') === (plotPins[v.spot].part === 'partGreen') ? v.spot : ''
      if (!tapped && ['White', 'Red', 'Blue', 'Green'].includes(pinArea)) $('holeBoard').value = pinArea
      loading = false
      update(group, n)
      switchPins(!!v.pinsOnly, false)
      paintHand()
    }
    function commit(patch, checks = {}, focus = 0, opts = {}) {
      const copy = { ...edits }
      for (const [id, p] of Object.entries(patch)) {
        const n = +id
        if (p === undefined) delete copy[n]
        else copy[n] = checkRow(p, n)
      }
      track()
      edits = copy
      pinEnds = { ...pinEnds }
      for (const row of Object.values(patch)) if (row) for (const k of ends(row)) delete pinEnds[k]
      for (const [n, ok] of Object.entries(checks))
        if (ok) done.add(+n)
        else done.delete(+n)
      holeMarks = { ...holeMarks }
      for (const k of cableSeats().keys()) delete holeMarks[pins[k].address]
      nextId = Math.max(nextId, 1001, ...Object.keys(edits).map((n) => +n + 1))
      if (diagram) showDiagram(false)
      const old = group
      mount(true)
      logical = false
      if (opts.changes) {
        checkedOnly = unchecked = false
        return browse('changed')
      }
      if (focus && resultNumbers().includes(focus)) update(old, focus)
      else if (focus) {
        checkedOnly = unchecked = false
        browse('all', focus)
      } else {
        selected = 0
        refresh()
        fit()
      }
    }
    function undoLast() {
      if (!undo.length) return
      const prev = decode(undo.pop())
      use(prev)
      restore(prev.view)
      save()
    }
    function rebuild() {
      occupied = {}
      joints = {}
      const rows = {}
      for (const n of actualIds()) {
        const p = get(n),
          b = backed(n),
          r = { ...b, ...p }
        const fresh = !base.lines[n],
          moved = fresh || !exact(p, b),
          off = b.state === 'park'
        const pts = moved ? ends(p).map((k) => pins[k].xy) : b.pts
        const len = pts
          .slice(1)
          .reduce((sum, t, i) => sum + Math.hypot(t[0] - pts[i][0], t[1] - pts[i][1]), 0)
        const pinCount = ends(p).filter((k) => strip(k)).length
        const supply = ends(p).some((k) => ['partSupply', 'partSpeaker', 'partInlet'].includes(pins[k].part))
        Object.assign(r, {
          start: label(p.a),
          end: label(p.b),
          title: displays(p.a) + ' → ' + displays(p.b),
          color: tone(p.sleeve),
          tag: p.name || b.tag || 'Added cable',
          memo: p.note,
          note: p.note || (moved ? 'Your route. Check the actual pins and continuity before power.' : b.note),
          kind: off
            ? 'Leave open'
            : b.state === 'later'
              ? 'Connect later'
              : fresh
                ? 'Added cable'
                : changed(n)
                  ? 'Edited lead'
                  : b.kind,
          coord: ends(p)
            .map((k) => (pins[k].strip ? label(k) : label(k).match(/\[(.+?)\]/)?.[1] || displays(k)))
            .join(' → '),
          batch: stageName(p.stage),
          pic: b.pic || 'top',
          sig: p.signal,
          group: b.group || 'T',
          state: b.state || 'fit',
          pair: 0,
          pts,
          rid: n,
        })
        if (moved)
          Object.assign(r, {
            need:
              Math.ceil(
                (len + Math.max(12, 0.1 * len) + (ends(p).some((k) => k.includes('.top')) ? 20 : 0)) / 5,
              ) / 2,
            route: Math.round(len * 10) / 10,
            direct: Math.round(len) / 10,
            part: off
              ? 'Leave open'
              : supply || b.part === 'Rated lead'
                ? 'Rated lead'
                : ['F–F', 'F–M', 'M–M'][pinCount],
            run: off ? 'Keep open' : 'Your route · straight span, check reach',
            via: joins(p).join(' + '),
          })
        if (realCable(n, p)) {
          r.start = nicePin(p.a)
          r.end = nicePin(p.b)
          r.coord = r.title = r.start + ' → ' + r.end
        }
        if (isBridge(n, p)) {
          r.start = pins[p.a].address
          r.end = pins[p.b].address
          r.coord = r.title = r.start + ' ↔ ' + r.end
          r.run = 'Short ground jumper'
          r.kind = 'Ground jumper'
        }
        rows[n] = r
        for (const k of ends(p)) {
          if (staleSeat(n, p, k)) continue
          ;(occupied[k] ??= []).push(n)
          if (strip(k)) (joints[strip(k)] ??= []).push(n)
        }
      }
      return rows
    }
    function peers(n) {
      const r = spec.lines[n]
      if (!r || oldSlot(n, r)) return []
      return [...new Set(joins(r).flatMap((code) => joints[code] || []))].filter((t) => n !== t)
    }
    function config() {
      for (const key of ['plan', 'now', 'later', 'parked', 'delta', 'stack']) {
        const g = spec.groups[key]
        if (!g) continue
        g.nums = g.nums.filter((n) => spec.order.includes(n))
        if (['plan', 'now'].includes(key))
          g.nums = [...new Set(g.nums.concat(spec.order.filter((n) => n > 1000)))]
        byKey[key] = new Set(g.nums)
      }
    }
    function mount(on) {
      if (!active && !on) {
        projectColours()
        return
      }
      cache = ''
      active = on
      logical = false
      selected = 0
      for (const k of Object.keys(memory)) delete memory[k]
      if (!active) {
        spec.lines = base.lines
        spec.order = base.order
        spec.groups = base.groups
        spec.fitIds = base.fitIds
        spec.shades = base.shades
        items.splice(0, items.length, ...base.rows)
        list.replaceChildren(...items, $('empty'))
        if (!allowed(spec.groups, group)) group = 'all'
        projectColours()
      } else {
        const rows = rebuild()
        const order = actualIds().sort((a, b) => rows[a].stage - rows[b].stage)
        spec.lines = { ...base.lines, ...rows }
        spec.order = order
        spec.fitIds = order.filter((n) => rows[n].state !== 'park')
        const groups = (spec.groups = bag(
          Object.entries(base.groups).map(([k, g]) => [k, { ...g, nums: g.nums.filter((n) => rows[n]) }]),
        ))
        groups.all.nums = order.slice()
        groups.all.title = 'My bench · fitted routes'
        groups.changed = {
          name: 'Changes',
          title: 'Edited and added cables',
          note: 'Use Changes to restore removed leads.',
          nums: order.filter(changed),
          pic: 'under',
        }
        groups.stereoPlan = {
          name: 'Stereo on A',
          title: 'Two microphones on A',
          note: 'A GP18 → SCK · GP19 → WS · GP21 ← both SD. Mic 1 L/R → GND (087). Mic 2 L/R → A 3V3 (103).',
          nums: order.filter((n) => stereoIds.includes(n)),
          pic: 'under',
        }
        const touch = (n, f) => ends(rows[n]).some((k) => f(pins[k]))
        for (const k of spec.stageKeys) groups[k].nums = order.filter((n) => 'step' + rows[n].stage === k)
        for (const k of spec.colourKeys)
          groups[k].nums = order.filter(
            (n) => (allowed(palette, rows[n].sleeve) ? rows[n].sleeve : 'custom') === groups[k].shade,
          )
        for (const k of spec.signalKeys) groups[k].nums = order.filter((n) => rows[n].sig === k)
        for (const k of spec.componentKeys) {
          if (/^partP[1-4]$/.test(k)) continue
          groups[k].nums = order.filter((n) =>
            [n, ...peers(n)].some((t) =>
              touch(t, (p) => p.part === k || (k === 'partGreen' && p.part === 'partDAC')),
            ),
          )
        }
        groups.partMic2.name = 'Mic 2 · A right'
        for (const [k, p] of [
          ['viaL', 'partWhite'],
          ['viaB', 'partBlue'],
          ['viaR', 'partRed'],
          ['board', 'partWhite'],
        ])
          groups[k].nums = order.filter((n) => touch(n, (q) => q.part === p))
        for (const [k, t] of [
          ['gnd', ['sigGround']],
          ['logic', ['sigV3A']],
          ['power', ['sigFive', 'sigVBUS']],
        ])
          groups[k].nums = order.filter((n) => t.includes(rows[n].sig))
        for (const k of spec.sharedKeys) {
          const code = k.slice(4)
          if (k.startsWith('join')) groups[k].nums = [...new Set(joints[code] || [])]
          if (k === 'sharedAll')
            groups[k].nums = order.filter(
              (n) => !oldSlot(n, rows[n]) && joins(rows[n]).some((j) => joints[j]?.length > 2),
            )
        }
        config()
        index = {}
        const rowset = order.map((n) => {
          const r = rows[n]
          const btn = document.createElement('button')
          btn.id = 'wire-' + n
          btn.dataset.row = String(n)
          btn.type = 'button'
          if (changed(n)) btn.classList.toggle('twinEdited', true)
          btn.innerHTML =
            '<span class="idkeep"><b id="flag-' +
            n +
            '"></b><span class="code">' +
            number(n) +
            '</span></span><i class="dotkey" style="--tone:' +
            r.color +
            '"></i><span class="leadtext">' +
            htm(r.start) +
            '<span class="end">' +
            htm(r.end) +
            ' · ' +
            htm(r.sleeve) +
            '</span>' +
            (changed(n) || r.state === 'later' || r.state === 'park'
              ? '<small>' + htm(r.name || r.kind) + '</small>'
              : '') +
            '</span><span class="routetext" hidden id="route-' +
            n +
            '"></span><span class="stock" id="stock-' +
            n +
            '"></span>'
          btn.onclick = (event) => toggleWire(n, event)
          index[n] = norm(
            [
              number(n),
              pins[r.a]?.address,
              pins[r.b]?.address,
              r.start,
              r.end,
              r.tag,
              r.batch,
              r.note,
              r.sleeve,
              r.coord,
              r.kind,
              groups[r.sig]?.name,
              ...spec.componentKeys.filter((k) => groups[k].nums.includes(n)).map((k) => groups[k].name),
              ...peers(n).map((k) => rows[k].title),
            ].join(' '),
          )
          return btn
        })
        items.splice(0, items.length, ...rowset)
        list.replaceChildren(...items, $('empty'))
      }
      for (const [k, g] of Object.entries(spec.groups)) byKey[k] = new Set(g.nums)
      const lengthsSaved = [...chosen.length]
      setSizes()
      for (const k of lengthsSaved) if (lengths.includes(k)) chosen.length.add(k)
    }
    function mode(on, toLogical = false) {
      const id = selected
      const k = group
      if (diagram) showDiagram(false)
      mount(on)
      logical = !on && toLogical
      if (logical) chosen.length.clear()
      let n = id && spec.order.includes(id) ? rootId(id) : 0
      if (!spec.groups[k]) return browse('all', n)
      update(k, n)
    }
    function elSVG(parent, tag, attrs, txt = '') {
      const node = document.createElementNS('http://www.w3.org/2000/svg', tag)
      for (const [k, v] of Object.entries(attrs)) node.setAttribute(k, v)
      if (txt) node.textContent = txt
      parent.append(node)
      return node
    }
    function draw(vis) {
      paintPins()
      painted.clear()
      const lines = $('userWires'),
        nets = $('userStrips')
      lines.replaceChildren()
      nets.replaceChildren()
      if (active && selected) {
        for (const code of joins(spec.lines[selected])) {
          if (oldContact(selected)) continue
          const coords = strips[code].map((k) => pins[k].xy)
          const [x1, y1] = coords[0],
            [x2, y2] = coords.at(-1)
          elSVG(nets, 'line', {
            x1,
            y1,
            x2,
            y2,
            stroke: '#ffe478',
            'stroke-width': 2.35,
            'stroke-linecap': 'round',
            'pointer-events': 'none',
          })
          for (const [x, y] of coords)
            elSVG(nets, 'circle', { cx: x, cy: y, r: 0.49, fill: '#465c5d', 'pointer-events': 'none' })
        }
      }
      for (const n of vis) {
        if (!included(n)) continue
        const ids = idsOf(n),
          r = spec.lines[n]
        if (!logical && oldContact(n)) {
          painted.add(n)
          continue
        }
        if (
          !r ||
          (active ? !changed(n) || !get(n) : !ids.some((t) => spec.lines[t].sleeve !== base.lines[t].sleeve))
        )
          continue
        const d = logical && ids.length === 2 ? route(n) : null
        const path = d ? d.points : r.pts
        const last = spec.lines[ids.at(-1)]
        painted.add(n)
        const g = elSVG(lines, 'g', { 'data-step': n, opacity: selected && n !== selected ? 0.48 : 1 })
        elSVG(
          g,
          'title',
          {},
          ids.map((t) => number(t) + ' · ' + spec.lines[t].sleeve).join(' / ') +
            ' · ' +
            (d ? d.a + ' → ' + d.b : r.title),
        )
        const strokePath = (pts, stroke, w) =>
          elSVG(g, 'polyline', {
            points: pts.map((pt) => pt.join(',')).join(' '),
            fill: 'none',
            stroke,
            'stroke-width': w,
            'stroke-linejoin': 'round',
            'stroke-linecap': 'round',
          })
        strokePath(path, '#fff', 1.57)
        strokePath(path, '#27373c', 1.12)
        if (d && last.color !== r.color) {
          const mid = path[0].map((v, i) => (v + path[1][i]) / 2)
          strokePath([path[0], mid], r.color, 0.82)
          strokePath([mid, path[1]], last.color, 0.82)
        } else strokePath(path, r.color, 0.82)
        for (const [k, col] of [
          [r.a, r.color],
          [last.b, last.color],
        ]) {
          const rgb = parseInt(col.slice(1), 16),
            luma = 0.299 * (rgb >> 16) + 0.587 * ((rgb >> 8) & 255) + 0.114 * (rgb & 255)
          symbol(g, k, col, luma > 144 ? '#182c35' : '#fff', luma > 144 ? '#203d49' : '#fff')
        }
      }
    }
    function info(o) {
      if (diagram) return
      const box = $('routeHint')
      box.replaceChildren()
      box.hidden = true
      if (!o) {
        if (['sigGP26', 'sigGP28', 'joinU19', 'joinU21', 'step15'].includes(group)) {
          $('note').textContent =
            'GP26 and GP28 are two separate lines across A, B, C and D. Choose a lead to edit its colour or hole.'
          return
        }
        if (shown.length)
          $('note').textContent =
            group === 'stereoPlan'
              ? spec.groups.stereoPlan.note
              : 'Your cables and colours. Choose a lead to see its pins and the other leads on its strips. The drawings and tables below show the original plan.'
        return
      }
      if (changed(selected))
        $('note').textContent =
          (o.name ? o.name + ' · ' : '') +
          (o.memo ||
            (base.lines[selected] && exact(base.lines[selected], o)
              ? o.note
              : 'Your recorded route. Verify with power off.')) +
          (o.state === 'later' ? ' · Connect later.' : '')
      if (spares.includes(selected) && o.signal === sigOf(selected))
        $('note').textContent =
          (o.memo ? o.memo + ' · ' : '') +
          (selected < 115 ? 'GP26' : 'GP28') +
          ' links all four boards. Its firmware role is open.'
      for (const j of joins(o)) {
        const wrap = document.createElement('div')
        wrap.className = 'tweenInfo'
        const header = document.createElement('strong')
        header.textContent = bankName(strips[j][0]) + ' · ' + j + ' · shared holes'
        wrap.append(header)
        const tray = document.createElement('div')
        tray.className = 'pinTray'
        for (const k of strips[j]) {
          const arr = occupied[k] || []
          if (arr.length && arr.every((n) => !included(n))) {
            const held = document.createElement('span')
            held.textContent = '.' + pins[k].hole + ' hidden'
            tray.append(held)
            continue
          }
          const btn = document.createElement('button')
          btn.type = 'button'
          btn.className = arr.includes(selected) ? 'here' : arr.length ? 'live' : ''
          btn.textContent =
            (pins[k].address?.split(' ')[1] || '.' + pins[k].hole) +
            ' ' +
            (arr.length ? arr.map(number).join('/') : '＋')
          btn.title = arr.length ? arr.map((t) => spec.lines[t].title).join(' / ') : 'Add a lead here'
          btn.onclick = () => (arr.length ? focusLead(arr[0]) : edit(0, k))
          tray.append(btn)
        }
        wrap.append(tray)
        box.append(wrap)
        box.hidden = false
      }
      const alert = hazards(o, selected).filter((t) => !t.includes('shares copper'))
      if (alert.length) {
        const a = document.createElement('span')
        a.textContent = alert.join(' ')
        box.append(a)
        box.hidden = false
      }
    }
    function after() {
      quickSync()
      updateContacts()
      wireReport()
      $('asBuilt').setAttribute('aria-pressed', String(active))
      if (active) $('physical').setAttribute('aria-pressed', 'false')
      $('editWire').textContent = selected
        ? 'Edit ' + (active ? number(selected) : idsOf(selected).map(number).join(' + '))
        : 'Edit lead'
      $('showGP26').setAttribute(
        'aria-pressed',
        String(['sigGP26', 'sigGP28', 'joinU19', 'joinU21', 'step15'].includes(group)),
      )
      $('pairGuide').setAttribute('aria-pressed', String(group === 'stereoPlan'))
      $('reviewEdits').textContent = 'Changes · ' + Object.keys(edits).length
      $('undoWire').disabled = !undo.length
      $('csvDownload').textContent = active ? 'Save actual cables · CSV' : 'Save lead list · CSV'
      $('editWire').title = selected ? 'Set actual colour and endpoints' : 'Pick a lead from the list to edit'
      const all = checkedOnly && group === 'all' && !search.value && !fields.some((a) => chosen[a].size)
      $('allConnected').setAttribute('aria-pressed', String(all))
      const count = visibleIds(spec.fitIds).filter(reviewed).length
      $('allConnected').textContent = 'All connected · ' + count
      $('allConnected').title =
        'Show ' + count + (logical ? ' complete connections' : ' checked leads') + ' in this view'
      $('benchHint').textContent = checkedOnly
        ? 'Connected only · Toggle Connected for the rest.'
        : active
          ? 'My bench · Tap a colour to apply it immediately.'
          : 'Select wires and tap a colour. Undo reverses the batch.'
      if (
        checkedOnly &&
        !selected &&
        !['sigGP26', 'sigGP28', 'joinU19', 'joinU21', 'step15'].includes(group)
      ) {
        if (all) $('lineName').textContent = 'All connected'
        $('note').textContent = shown.length
          ? 'Checked means connected. Select a lead to change its colour, move a plug or undo the check.'
          : 'No connected leads in this view. Toggle Connected or select All connected.'
      }
      if (auto) save()
    }
    function focusLead(n) {
      if (!active) mount(true)
      if (!get(n)) return changes()
      if (shown.includes(n) && resultNumbers().includes(n)) update(group, n)
      else {
        checkedOnly = unchecked = false
        browse('all', n)
      }
    }
    const dia = $('twDialog'),
      body = $('twBody'),
      footer = $('twFoot')
    function close() {
      if (dia.open) dia.close()
    }
    function error(msg) {
      $('twError').textContent = msg
      $('twError').hidden = !msg
    }
    function modal(title, html) {
      $('twHead').textContent = title
      body.innerHTML = html
      footer.replaceChildren()
      error('')
      if (!dia.open) dia.showModal()
      dia.scrollTop = 0
    }
    function action(title, fn, style = '', parent = footer) {
      const b = document.createElement('button')
      b.type = 'button'
      b.textContent = title
      b.className = style
      b.onclick = () => {
        try {
          fn()
        } catch (e) {
          error(e.message)
        }
      }
      parent.append(b)
      return b
    }
    function options(values, sel, caption) {
      return values
        .map(
          (k) =>
            '<option value="' +
            htm(k) +
            '"' +
            (String(sel) === String(k) ? ' selected' : '') +
            '>' +
            htm(caption(k)) +
            '</option>',
        )
        .join('')
    }
    function hazards(p, n, ignore = []) {
      const warn = []
      for (const k of ends(p)) {
        if (powerFor(k))
          warn.push(pins[k].address + ' belongs to ' + powerFor(k).net + '. ' + powerFor(k).note)
        if (staleSeat(n, p, k)) continue
        const owners = (occupied[k] || []).filter((t) => t !== n && !ignore.includes(t))
        if (owners.length)
          warn.push(label(k) + ' is already assigned to ' + owners.map(number).join(', ') + '.')
        if (strip(k)) {
          const others = [...new Set(joints[strip(k)] || [])].filter((t) => t !== n && !ignore.includes(t))
          if (others.length)
            warn.push(strip(k) + ' shares copper with ' + others.map(number).join(', ') + '.')
        }
      }
      if (strip(p.a) && strip(p.a) === strip(p.b)) warn.push('Both holes are already joined.')
      return warn
    }
    function validateMove(p, n, ignore = []) {
      assert(p.a && p.b && p.a !== p.b, 'Choose two different contacts.')
      for (const k of ends(p)) {
        if (staleSeat(n, p, k)) continue
        const occupiedBy = (occupied[k] || []).filter((t) => t !== n && !ignore.includes(t))
        assert(
          !occupiedBy.length,
          label(k) +
            ' is already used by ' +
            occupiedBy.map(number).join(', ') +
            '. Move that plug first or use a free hole on the same strip.',
        )
      }
      assert(
        !strip(p.a) || strip(p.a) !== strip(p.b),
        'Both plugs would sit on one connected strip. Choose another strip.',
      )
    }
    function pinSelect(side, heading, k) {
      const bank = k ? pins[k].bank : ''
      return (
        '<div class="tGrid"><label>' +
        heading +
        ' · board<select id="bank' +
        side +
        '">' +
        options(['', ...banks], bank, (b) => spec.banks[b] || 'Choose board…') +
        '</select></label><label>Pin or breadboard hole<select id="pin' +
        side +
        '"></select></label></div>'
      )
    }
    function populate(side, k, n) {
      const b = $('bank' + side).value
      const keys = bankKeys[b] || []
      $('pin' + side).innerHTML = options(['', ...keys], k, (t) => {
        if (!t) return 'Choose contact…'
        const taken = (occupied[t] || []).filter((i) => i !== n)
        return (
          (pins[t].address ? pins[t].address + '  ·  ' : '') +
          (powerFor(t) ? powerFor(t).net + '  ·  ' : '') +
          label(t) +
          (taken.length ? '  ·  used ' + taken.map(number).join(', ') : '')
        )
      })
    }
    function colours(p) {
      let key = p.sleeve
      $('swatches').replaceChildren()
      const pick = (t) => {
        key = t
        $('tint').value = tone(t)
        $('colourName').textContent = titleCase(t)
        for (const e of $('swatches').children)
          e.setAttribute('aria-pressed', String(e.dataset.colour === key))
      }
      for (const [k, v] of Object.entries(palette)) {
        const b = action(titleCase(k), () => pick(k), 'swatch', $('swatches'))
        b.dataset.colour = k
        b.title = titleCase(k)
        b.setAttribute('aria-label', titleCase(k))
        b.style.setProperty('--sw', v)
      }
      $('tint').oninput = (e) => pick(e.target.value)
      pick(key)
      return () => key
    }
    function edit(n, pre = '') {
      if (!active) rebuild()
      if (n && !get(n)) return changes()
      const r = n
        ? get(n)
        : {
            a: pre,
            b: '',
            name: '',
            note: '',
            sleeve: pinEnds[pre] || 'yellow',
            stage: pinEnds[pre] ? 3 : group.startsWith('step') && group !== 'step16' ? +group.slice(4) : 1,
            signal: pinEnds[pre]
              ? 'sigGround'
              : axis === 'signal' && spec.signalKeys.includes(group)
                ? group
                : '',
          }
      const b = backed(n),
        pair = base.lines[n]?.pair
      if (b.state === 'park') return modalOpen(n)
      const title = n
        ? 'Edit lead ' +
          number(n) +
          (spares.includes(n) && r.signal === sigOf(n) ? (n < 115 ? ' · GP26' : ' · GP28') : '')
        : 'Add a cable'
      const blue =
        pair && get(pair)
          ? '<p class="tSub">This is one of two jumpers. The other is ' + number(pair) + '.</p>'
          : ''
      const head = n ? '<div class="tChip">' + htm(displays(r.a)) + ' → ' + htm(displays(r.b)) + '</div>' : ''
      const part =
        n && base.lines[n]
          ? '<p class="tSub">Original · ' + htm(base.lines[n].title) + ' · ' + htm(b.sleeve) + '</p>'
          : ''
      const stageOpt = options(
        spec.stageKeys.filter((k) => k !== 'step16').map((k) => Number(k.slice(4))),
        r.stage,
        (x) => x + ' · ' + stageName(x),
      )
      const sigOpt = options(['', ...spec.signalKeys], r.signal, (k) => spec.groups[k]?.name || 'Other')
      modal(
        title,
        head +
          blue +
          '<div class="tRow" id="routeActions"></div><h3>Colour · <span id="colourName"></span></h3><div class="tRow"><div id="swatches"></div><input id="tint" aria-label="Custom colour" type="color"></div>' +
          pinSelect('A', 'From', r.a) +
          pinSelect('B', 'To', r.b) +
          '<div class="tSub" id="occupied"></div>' +
          '<div class="tRow"><label class="half">Label<input type="text" id="userTitle" maxlength="80" placeholder="Optional" value="' +
          htm(r.name) +
          '"></label><label><input id="userCheck" type="checkbox" ' +
          (n && done.has(n) ? 'checked' : '') +
          '> Connected</label></div>' +
          '<details id="moreInfo" ' +
          (n ? '' : 'open') +
          '><summary>Step, signal and notes</summary><div class="tRow"><label class="half">Step<select id="userStage">' +
          stageOpt +
          '</select></label><label class="half">Signal<select id="userSignal">' +
          sigOpt +
          '</select></label></div><label>Notes<input type="text" maxlength="360" id="userNote" value="' +
          htm(r.note) +
          '"></label></details>' +
          part +
          '<p class="tSub">This records the wiring. Verify the electrical connections separately with power off.</p>',
      )
      const col = colours(r)
      const read = () => ({
        ...r,
        a: $('pinA').value,
        b: $('pinB').value,
        sleeve: col(),
        name: $('userTitle').value.trim(),
        note: $('userNote').value.trim(),
        stage: Number($('userStage').value),
        signal: $('userSignal').value,
      })
      const updateContact = () => {
        error('')
        const p = read(),
          msgs = hazards(p, n)
        if (n && !exact(p, r) && base.lines[n]) msgs.push('Check the new endpoints before keeping the tick.')
        $('occupied').textContent = msgs.join(' ')
      }
      for (const side of ['A', 'B']) {
        populate(side, side === 'A' ? r.a : r.b, n)
        $('bank' + side).onchange = () => {
          populate(side, '', n)
          updateContact()
        }
        $('pin' + side).onchange = updateContact
      }
      updateContact()
      const panel = $('routeActions')
      if (n) {
        if (pair && get(pair)) action('Edit ' + number(pair), () => edit(pair), '', panel)
        for (const j of joins(r)) action('Move strip ' + j, () => relocate(j, n), '', panel)
        if (!['Rated lead', 'Existing pair', 'Leave open'].includes(b.part))
          action('Via a breadboard', () => splitLead(n, read(), $('userCheck').checked), '', panel)
        if (
          pair &&
          get(pair) &&
          joins(r).length === 1 &&
          joins(get(pair)).includes(joins(r)[0]) &&
          ((oldSlot(n, r) && oldSlot(pair, get(pair))) || joints[joins(r)[0]]?.length === 2)
        )
          action('Use one cable', () => directLead(n, pair), '', panel)
        if (changed(n) && base.lines[n]) action('Reset lead', () => resetLead(n), '', panel)
        action('Remove', () => removeLead(n), 'danger')
      }
      action('Cancel', close)
      const go = action(
        n ? 'Save lead' : 'Add cable',
        () => {
          const p = read(),
            id = n || nextId
          validateMove(p, id)
          const row = JSON.stringify(p) === JSON.stringify(original(id)) ? undefined : p
          commit({ [id]: row }, { [id]: $('userCheck').checked }, id)
          close()
        },
        'primary',
      )
      go.id = 'wireApply'
    }
    function modalOpen(n) {
      modal(
        'Reserved contact ' + number(n),
        '<p>' +
          htm(base.lines[n].note) +
          '</p><p>This is an open-pin check. It has no fitted wire to edit.</p>',
      )
      action('Close', close)
    }
    function chooseLead() {
      if (selected) return edit(selected)
      modal(
        'Choose a lead',
        '<p>Pick a lead here or click a cable on the drawing.</p><label>Lead<select id="chooseId">' +
          options(
            (shown.length ? shown.flatMap(idsOf) : actualIds()).filter(
              (n) => get(n) && backed(n).state !== 'park',
            ),
            '',
            (n) => number(n) + ' · ' + displays(get(n).a) + ' → ' + displays(get(n).b),
          ) +
          '</select></label>',
      )
      action('Cancel', close)
      action(
        'Edit lead',
        () => {
          assert($('chooseId').value, 'Select a cable first.')
          edit(+$('chooseId').value)
        },
        'primary',
      )
    }
    function askChange(head, msg, ok, text) {
      modal(head, '<p>' + htm(msg) + '</p>')
      action('Cancel', close)
      action(
        text,
        () => {
          ok()
          close()
        },
        'primary',
      )
    }
    function removeLead(n) {
      askChange(
        'Remove ' + number(n) + '?',
        displays(get(n).a) +
          ' → ' +
          displays(get(n).b) +
          '. The original plan stays available. Undo restores the cable.',
        () => commit({ [n]: base.lines[n] ? null : undefined }, { [n]: false }),
        'Remove cable',
      )
    }
    function resetLead(n) {
      assert(base.lines[n], 'No original lead.')
      askChange(
        'Restore ' + number(n) + '?',
        base.lines[n].title + ' · ' + base.lines[n].sleeve + '. This keeps the current checkmark.',
        () => {
          rebuild()
          validateMove(original(n), n)
          commit({ [n]: undefined }, {}, n)
        },
        'Restore lead',
      )
    }
    function symbol(parent, k, fill, fg, stroke) {
      const p = pins[k],
        [x, y] = p.xy
      const shape = p.round
        ? '<circle r="1.101" stroke-width=".24"/>'
        : '<rect x="-1.07" y="-1.07" width="2.14" height="2.14" rx=".3" stroke-width=".2"/>'
      const badge =
        '<svg xmlns="http://www.w3.org/2000/svg" width="44" height="44" viewBox="-1.25 -1.25 2.5 2.5"><g fill="' +
        fill +
        '" stroke="' +
        stroke +
        '">' +
        shape +
        '</g><text y=".403" fill="' +
        fg +
        '" text-anchor="middle" font-size="' +
        (p.sym.length > 2 ? 0.88 : 1.13) +
        '" font-family="Arial, sans-serif" font-weight="700">' +
        htm(p.sym) +
        '</text></svg>'
      elSVG(parent, 'image', {
        'data-pin': k,
        x: x - 1.25,
        y: y - 1.25,
        width: 2.5,
        height: 2.5,
        transform: 'rotate(180 ' + x + ' ' + y + ')',
        href: 'data:image/svg+xml;charset=utf-8,' + encodeURIComponent(badge),
      })
    }
    function paintPins() {
      const fitted = $('donePins'),
        missing = $('missingPins')
      fitted.replaceChildren()
      missing.replaceChildren()
      $('greenPins').setAttribute('aria-pressed', String(green))
      $('amberPins').setAttribute('aria-pressed', String(amber))
      const marks = new Map()
      const partialPlan = ['plan', 'now', 'later', 'delta', 'stack', 'parked'].includes(group)
        ? new Set(spec.groups.plan.nums)
        : null
      for (const n of spec.fitIds) {
        const r = spec.lines[n],
          ok = done.has(n)
        if (!r || !included(n) || r.state === 'park' || (!active && !get(n))) continue
        if (!ok && partialPlan && !partialPlan.has(n)) continue
        for (const k of ends(r)) {
          if ((logical && r.pair && strip(k)) || oldContact(n) === k) continue
          if (!marks.has(k) || !ok) marks.set(k, ok)
        }
      }
      let count = 0
      for (const [k, ok] of marks) {
        if (ok) {
          if (green) symbol(fitted, k, '#007b3c', '#ffffff', '#72ffac')
        } else {
          count++
          if (amber) symbol(missing, k, '#ffc237', '#291d05', '#895204')
        }
      }
      markEnds(marks)
      $('amberPins').title =
        count +
        ' planned pin contacts are still unchecked. Ignored components and pins to leave open are excluded.'
    }
    function stripChooser(except, required) {
      const availableKeys = Object.keys(strips).filter(
        (j) => !powerFor(strips[j][0]) && j !== except && !joints[j]?.length && strips[j].length >= required,
      )
      assert(availableKeys.length, 'No unused strips are available.')
      return (
        '<label>Unused strip<select id="destStrip">' +
        options(availableKeys, '', (j) => bankName(strips[j][0]) + ' · ' + j) +
        '</select></label>'
      )
    }
    function relocate(j, n) {
      const stale = strip(oldSlot(n, get(n))) === j
      const ns = stale
        ? actualIds().filter((t) => strip(oldSlot(t, get(t))) === j)
        : [...new Set(joints[j] || [])]
      const lines = ns.map((t) => [t, get(t), ends(get(t)).find((k) => strip(k) === j)])
      modal(
        'Move all of ' + j,
        '<p>Move all ' +
          ns.length +
          ' plugs together. Pick the new strip and a different hole for each plug. Checks and colours follow the leads.</p>' +
          stripChooser(j, ns.length) +
          '<div id="moveRows"></div>',
      )
      const opts = () => {
        const dest = $('destStrip').value
        $('moveRows').innerHTML = lines
          .map(
            ([t, r, k]) =>
              '<div class="tGrid"><label>Lead ' +
              number(t) +
              ' · ' +
              htm(displays(r.a === k ? r.b : r.a)) +
              '</label><label>New hole<select id="hole' +
              t +
              '">' +
              options(strips[dest], strips[dest][pins[k].hole - 1], label) +
              '</select></label></div>',
          )
          .join('')
      }
      $('destStrip').onchange = opts
      opts()
      action('Cancel', close)
      action(
        'Move together',
        () => {
          const patch = {},
            used = new Set()
          for (const [t, r, k] of lines) {
            const dest = $('hole' + t).value
            assert(!used.has(dest), 'Each plug needs a different hole.')
            used.add(dest)
            patch[t] = { ...r, [r.a === k ? 'a' : 'b']: dest }
          }
          commit(patch, {}, n)
          close()
        },
        'primary',
      )
    }
    function splitLead(n, p, checked) {
      validateMove(p, n)
      assert(
        !['Rated lead', 'Existing pair', 'Leave open'].includes(backed(n).part),
        'Use a dedicated connection for this lead.',
      )
      modal(
        'Split ' + number(n) + ' at a breadboard',
        '<p>' +
          htm(label(p.a)) +
          ' → two jumpers → ' +
          htm(label(p.b)) +
          '</p>' +
          stripChooser('', 2) +
          '<div id="pickHoles" class="tGrid"></div><h3>Second lead · <span id="colourName"></span></h3><div class="tRow"><div id="swatches"></div><input id="tint" aria-label="Custom colour" type="color"></div><p class="tSub">Both jumpers inherit the current check. You can edit them individually afterwards.</p>',
      )
      const readColour = colours(p)
      const opts = () => {
        const holes = strips[$('destStrip').value]
        $('pickHoles').innerHTML =
          '<label>First jumper<select id="plug1">' +
          options(holes, holes[0], label) +
          '</select></label><label>Second jumper<select id="plug2">' +
          options(holes, holes[4], label) +
          '</select></label>'
      }
      $('destStrip').onchange = opts
      opts()
      action('Cancel', close)
      action(
        'Split into two',
        () => {
          const k = $('plug1').value,
            v = $('plug2').value
          assert(k !== v, 'Pick a separate hole for each jumper.')
          const x = nextId
          commit(
            { [n]: { ...p, b: k }, [x]: { ...p, a: v, sleeve: readColour() } },
            { [n]: checked, [x]: checked },
            n,
          )
          close()
        },
        'primary',
      )
    }
    function directLead(n, pair) {
      const code = joins(get(n))[0],
        avail = (t) => ends(get(t)).find((k) => strip(k) !== code)
      const head = base.lines[n].rid,
        tail = n === head ? pair : n
      const r = { ...get(head), a: avail(head), b: avail(tail) }
      validateMove(r, head, [tail])
      askChange(
        'Join with one cable?',
        displays(r.a) +
          ' → ' +
          displays(r.b) +
          '. Keep ' +
          number(head) +
          ' and remove ' +
          number(tail) +
          ' from My bench. The check is kept if both leads were checked.',
        () =>
          commit(
            { [head]: r, [tail]: null },
            { [head]: done.has(head) && done.has(tail), [tail]: false },
            head,
          ),
        'Use one cable',
      )
    }
    function changes() {
      const ns = Object.keys(edits).map(Number)
      modal(
        'Changes · ' + ns.length,
        ns.length
          ? '<p>Each row is a difference from the original plan. Choose a cable to inspect it.</p><div id="myList"></div>'
          : '<p>Choose any lead, then Edit lead to record its actual colour or holes. Add cable draws a new lead on My bench.</p>',
      )
      for (const n of ns) {
        const r = get(n),
          item = document.createElement('div'),
          lab = document.createElement('span')
        item.className = 'tLine'
        lab.textContent =
          (done.has(n) ? '✓ ' : '') +
          number(n) +
          ' · ' +
          (r
            ? (r.name ? r.name + ' · ' : '') + label(r.a) + ' → ' + label(r.b) + ' · ' + r.sleeve
            : 'Removed · ' + base.lines[n].title)
        item.append(lab)
        if (r) {
          action(
            'Find',
            () => {
              close()
              focusLead(n)
            },
            '',
            item,
          )
          action('Edit', () => edit(n), '', item)
        } else action('Restore', () => resetLead(n), '', item)
        $('myList').append(item)
      }
      action('Close', close)
      if (ns.some((n) => !!get(n)))
        action(
          'Show on map',
          () => {
            close()
            if (!active) mount(true)
            checkedOnly = unchecked = false
            browse('changed')
          },
          'primary',
        )
    }
    const stereoIds = [3, 61, 79, 80, 81, 82, 84, 85, 86, 87, 149, 63, 64, 65, 66, 68, 103, 141]
    function micView() {
      checkedOnly = unchecked = false
      if (!active) mount(true)
      browse('stereoPlan')
    }
    function download(content, mime, name) {
      const link = document.createElement('a'),
        url = URL.createObjectURL(new Blob([content], { type: mime }))
      link.href = url
      link.download = name
      document.body.append(link)
      link.click()
      link.remove()
      setTimeout(() => URL.revokeObjectURL(url), 20000)
    }
    function exportBench() {
      download(JSON.stringify(pack(), null, 2), 'application/json', 'miniMIDI-my-bench.json')
      status('Backup requested · ' + done.size + ' checks. If downloads are blocked, use More → Copy.')
    }
    function exportCopy() {
      const data = { ...pack(), seed: 'file-' + Date.now() }
      const template = /<template id="benchSeed">[\s\S]*?<\/template>/
      assert(template.test(originalDoc), 'Choose Save backup instead.')
      const doc = originalDoc.replace(
        template,
        () => '<template id="benchSeed">' + htm(JSON.stringify(data)) + '</template>',
      )
      download(doc, 'text/html;charset=utf-8', 'miniMIDI-my-bench.html')
    }
    function exportActual() {
      const quote = (s) => {
        const t = String(s)
        return '"' + (/^\s*[=+@-]/.test(t) ? "'" : '') + t.replaceAll('"', '""') + '"'
      }
      const rows = [['Cable', 'Connected', 'Colour', 'Label', 'From', 'To', 'Step', 'Signal', 'Notes']]
      for (const n of actualIds()) {
        const p = get(n),
          old = oldSlot(n, p),
          where = (k) => (staleSeat(n, p, k) ? 'Actual hole unknown' : pins[k].address || label(k))
        const from = ends(p).find((x) => confirmedPeer(x))
        if (from) {
          rows.push([
            number(n),
            'yes',
            p.sleeve,
            'Confirmed endpoints',
            traceName(from),
            traceName(confirmedPeer(from)),
            stageName(p.stage),
            '',
            'Same pair as lead ' +
              number(pinByKey.get(confirmedPeer(from))) +
              '. Intermediate path unspecified.',
          ])
          continue
        }
        if (n === 121 && done.has(n) && p.a === 'switch.hub' && p.b === 'pio.V') {
          rows.push([
            number(n),
            'yes',
            p.sleeve,
            'Hub VBUS',
            'Blue A1–5',
            'PIO V',
            stageName(p.stage),
            '5 V',
            'Recorded direct feed. The protected switch is only in the reference plan.',
          ])
          continue
        }
        rows.push([
          number(n),
          backed(n).state === 'park' ? 'open' : done.has(n) ? 'yes' : 'no',
          p.sleeve,
          p.name,
          where(p.a),
          where(p.b),
          stageName(p.stage),
          base.groups[p.signal]?.name || '',
          old ? 'Earlier hole superseded. Trace the actual end.' : p.note,
        ])
      }
      for (const [k, c] of Object.entries(pinEnds))
        rows.push(['', 'one end', c, '', label(k), 'Unknown', '', '', 'Reported at this pin only'])
      for (const g of report.powerGroups)
        rows.push([
          '',
          'power group',
          '',
          g.net,
          g.board + ' ' + g.letters,
          g.first + '–' + g.last,
          '',
          '',
          g.note,
        ])
      for (const [k, g] of Object.entries(report.stripAdapter)) {
        const peer = wireInfo(k).peer
        rows.push([
          '',
          'connector',
          (peer && pinColour(peer)) || g.extension,
          g.net,
          'RGB ' + g.strip,
          peer ? nicePin(peer) : g.destination,
          '',
          '',
          peer ? 'Saved position' : 'Individual hole unknown',
        ])
      }
      for (const [k, c] of Object.entries(padMarks))
        rows.push(['', 'pad', c, '', label(k), '', '', '', 'Pad observation only'])
      for (const [code, m] of Object.entries(bands))
        rows.push([
          '',
          'strip',
          m.colour,
          m.name,
          stripTitle(strips[code][0]),
          '',
          '',
          signalText(m.signal),
          'Five holes',
        ])
      for (const [code, r] of Object.entries(report.stripReadings || {}))
        if (!r.positions)
          rows.push([
            '',
            r.inferredCount ? 'count inferred' : 'strip count',
            '',
            describeRead(r),
            stripTitle(strips[code][0]),
            '',
            '',
            signalText(r.signal),
            r.note,
          ])
      for (const [k, end] of cableSeats())
        if (end.shade !== get(end.n).sleeve)
          rows.push([
            '',
            'end colour',
            end.shade,
            number(end.n),
            nicePin(k),
            nicePin(end.peer),
            '',
            '',
            'Colour at the breadboard',
          ])
      for (const [addr, c] of Object.entries(holeMarks))
        rows.push(['', 'hole', c, '', addr, '', '', '', 'Breadboard observation only'])
      download(
        '\uFEFF' + rows.map((a) => a.map(quote).join(',')).join('\r\n'),
        'text/csv;charset=utf-8',
        'miniMIDI-actual-cables.csv',
      )
    }
    function filePicker() {
      modal(
        'Open wiring',
        '<p>A backup restores your whole bench. An earlier R9f or R9g lead list adds its checked leads.</p><input type="file" id="openFile" aria-label="Select wiring file" accept=".json,.csv,application/json,text/csv"><p>Or paste the backup text here.</p><textarea id="pasteBench" aria-label="Wiring backup" rows="4" placeholder="Paste backup text…" maxlength="1500000"></textarea>',
      )
      $('openFile').onchange = async (e) => {
        try {
          const f = e.target.files[0]
          if (!f) return
          assert(f.size <= 1500000, 'File too large. Choose a JSON backup or CSV lead list.')
          readBackup(await f.text())
        } catch (err) {
          error(err.message)
        }
      }
      action('Cancel', close)
      action('Read pasted backup', () => readBackup($('pasteBench').value), 'primary')
    }
    function readBackup(raw) {
      const t = raw.replace(/^\uFEFF/, '').trim()
      assert(t, 'Choose a backup or paste the text.')
      if (t.startsWith('{')) {
        const d = decode(JSON.parse(t))
        const extras = [...done].filter(
          (n) => base.lines[n] && !d.checked.includes(n) && !allowed(d.edits, n) && !changed(n),
        )
        modal(
          'Restore this bench?',
          '<p>This file contains ' +
            d.checked.length +
            ' checked leads and ' +
            Object.keys(d.edits).length +
            ' edits, ' +
            Object.keys(d.holeColours).length +
            ' hole marks, ' +
            Object.keys(d.stripLabels).length +
            ' strip labels, ' +
            Object.keys(d.padColours).length +
            ' pad marks and ' +
            Object.keys(d.pinEnds).length +
            ' single ends. Restoring replaces this view and your current edits. Undo is available.</p>' +
            (extras.length
              ? '<label><input id="keepMore" type="checkbox"> Keep ' +
                extras.length +
                ' other checks on unchanged leads</label>'
              : ''),
        )
        action('Cancel', close)
        action(
          'Restore bench',
          () => {
            track()
            if (extras.length && $('keepMore').checked) d.checked.push(...extras)
            origin = 'Restored backup'
            use(d)
            restore(d.view)
            save()
            close()
          },
          'primary',
        )
      } else {
        const added = [...readChecks(t)].filter((n) => !done.has(n) && get(n) && exact(get(n), base.lines[n]))
        askChange(
          'Import checks?',
          added.length +
            ' new checks on matching original leads. Existing checks and cable edits stay in place.',
          () => {
            track()
            for (const n of added) done.add(n)
            origin = 'Imported checks'
            refresh()
            fit()
          },
          'Import',
        )
      }
    }
    function more() {
      modal(
        'Keep your wiring',
        '<p>Changes save in this browser when storage is available. Another preview may have separate storage. Use <b>Save backup</b> before switching, then <b>Open</b> in the new guide.</p>' +
          '<h3>One file with the guide and your work</h3><div id="copyOptions" class="tRow"></div><p class="tSub">The HTML contains your map and drawings. The JSON backup contains only wiring data. CSV is a readable list.</p>' +
          '<h3>When downloads are blocked</h3><p>Copy this text. Save it somewhere private or paste it into Open on the next guide.</p><textarea id="copyPayload" rows="4" readonly aria-label="Copyable wiring data"></textarea><div class="tRow" id="copyControls"></div>' +
          '<h3>Reading the map</h3><p>Green marks connected pins and amber marks missing ones, even when filtered. Ignore components hides their pins. Choose a signal and tap a colour to update all shown leads. Pick several lets you tap any rows, or Shift-click a range. In Endpoints view both leads of a pair change together. Use Individual leads to change one. Undo reverses a whole batch at once. Hide connected removes completed entries from lists. Unchecked filters wires. Ignore components hides their leads and adjusts the count. Select Show all to restore them with checks intact. A check on an endpoint covers both suggested jumpers. My bench shows separate leads, including the ones you add. Strip diagrams show proposed holes. Four additional ground ends are listed separately until the other plugs are identified.</p>' +
          '<p class="tSub">White, red and blue each have two isolated banks. Red R₂ and blue B₂ use the opposite half, counting strips in the same direction. Each numbered strip connects only its five holes. Leave the outer rails unused.</p>',
      )
      $('copyPayload').value = JSON.stringify(pack())
      action('Save my HTML', exportCopy, '', $('copyOptions'))
      action('Cable list · CSV', exportActual, '', $('copyOptions'))
      action(
        'Copy',
        async () => {
          const area = $('copyPayload')
          area.focus()
          area.select()
          try {
            await navigator.clipboard.writeText(area.value)
            $('copyMsg').textContent = 'Copied'
          } catch (e) {
            $('copyMsg').textContent = 'Text selected. Copy it using your keyboard or menu.'
          }
        },
        '',
        $('copyControls'),
      )
      const msg = document.createElement('span')
      msg.id = 'copyMsg'
      $('copyControls').append(msg)
      if (rawSeed.trim()) action('Restore embedded panel', () => readBackup(rawSeed), '', $('copyOptions'))
      action(
        'Start empty',
        () =>
          readBackup(
            JSON.stringify({
              format: 'miniMIDI-wiring',
              version: 1,
              plan: 'R9j',
              checked: [],
              edits: {},
              pins: {},
              view: { active: true, pinsOnly: true },
            }),
          ),
        '',
        $('copyOptions'),
      )
      action('Close', close)
      action('Save backup', exportBench, 'primary')
    }
    const boardDots = [],
      boardTabs = new Map(),
      boardPanes = new Map()
    const pinTitle = (k, lead) => displayName(k) + (lead ? ' · ' + number(lead) : '')
    const displayName = (k) =>
      sdIndex[k] ? 'SD · ' + sdIndex[k] + ' from power' : pins[k].label.replace(/ \[.*?\]$/, '')
    function selectHeader(key) {
      for (const [name, tab] of boardTabs) {
        tab.setAttribute('aria-pressed', String(name === key))
        boardPanes.get(name).hidden = name !== key
      }
      $('readerNote').textContent =
        key === 'A'
          ? 'Read each pair from left to right with the SD card at the top. H2 starts at GND and H1 starts at 5 V. The small number is the header contact.' +
            (Object.values(boardA).some((e) => e.status !== 'reported')
              ? ' Amber marks possible colours. Check GP6 and GP5.'
              : '')
          : key === 'Probe'
            ? 'The four-port plan sends GP9 to D GP1 and receives D GP0 on GP10. GP7 carries A SWDIO. The corner at GP8 stays open.'
            : key === 'D'
              ? 'White moves to GP26. GP15 stays open. Green GP0 goes to probe GP10 and blue GP1 to probe GP9.'
              : key === 'Modules'
                ? 'Read both mics counterclockwise from GND on the underside. Tap a pin to trace its lead.'
                : 'Start at GP0. Both rows wrap after ten positions. Pins 13, 18 and 23 are GND. A dotted lead with a question mark has no recorded far end.'
    }
    function setupHeader() {
      const tabs = $('boardTabs'),
        panes = $('boardPanes')
      for (const name of ['A', 'Probe', 'D', 'C', 'B', 'Modules']) {
        const tab = document.createElement('button')
        tab.textContent = {
          A: 'A · RP2350B',
          Probe: 'Probe',
          D: 'Zero D',
          C: 'YD C',
          B: 'YD B',
          Modules: '7 peripherals',
        }[name]
        tab.type = 'button'
        tab.onclick = () => selectHeader(name)
        tabs.append(tab)
        boardTabs.set(name, tab)
        if (name === 'Modules') {
          boardPanes.set(name, $('contactRows'))
          continue
        }
        const data = spec.headers[name],
          yd = data.length === 40
        const pane = document.createElement('div')
        pane.className = 'headerPins'
        panes.append(pane)
        boardPanes.set(name, pane)
        const blocks =
          name === 'A'
            ? [
                [0, 10, 'H2 · GND'],
                [10, 20, 'H2 · GP44'],
                [20, 30, 'H2 · GP34'],
                [30, 40, 'H1 · 5 V'],
                [40, 50, 'H1 · GP6'],
                [50, 60, 'H1 · GP16'],
              ]
            : yd
              ? [
                  [0, 10, 'p1 – 10'],
                  [10, 20, 'p11 – 20'],
                  [20, 30, 'p21 – 30'],
                  [30, 40, 'p31 – 40'],
                ]
              : [
                  [0, 9, 'First side'],
                  [9, 14, 'Short edge'],
                  [14, 23, 'Return'],
                ]
        for (const [lo, hi, title] of blocks) {
          const row = document.createElement('div'),
            caption = document.createElement('strong'),
            cells = document.createElement('div')
          caption.textContent = title
          row.append(caption)
          row.append(cells)
          pane.append(row)
          for (const entry of data.slice(lo, hi)) {
            const button = document.createElement('button'),
              dot = document.createElement('i'),
              text = document.createElement('span')
            const ref = document.createElement('small'),
              lab = document.createElement('b')
            button.type = 'button'
            button.dataset.headerPin = entry.k
            dot.setAttribute('aria-hidden', 'true')
            ref.textContent = entry.ref ? entry.ref.split('.')[1] : 'p' + entry.i
            lab.textContent = entry.pin
            button.append(ref)
            button.append(dot)
            button.append(lab)
            button.append(text)
            cells.append(button)
            boardDots.push({ button, dot, text, entry })
          }
        }
      }
      selectHeader('A')
    }
    function syncHeader(byPin) {
      let free = 0
      for (const { button, dot, text, entry } of boardDots) {
        const { k } = entry,
          n = byPin.get(k),
          p = n && get(n)
        const loose = !p && pinEnds[k],
          possible = tentative(k),
          shade = padMarks[k] || (boardA[k] ? pinColour(k) : p ? p.sleeve : loose || 'open')
        const suppressed = ignored.has(pins[k].part) || (n && !included(n))
        if (loose) free++
        text.textContent = (shade || 'unknown') + (loose || (possible && shade) ? ' ?' : '')
        button.dataset.uncertain = possible ? 'yes' : 'no'
        dot.style.backgroundColor = shade && shade !== 'open' ? tone(shade) : 'transparent'
        button.disabled = pinView ? ignored.has(pins[k].part) : (!p && !loose) || !!suppressed
        button.dataset.free = loose ? 'yes' : 'no'
        button.setAttribute('aria-pressed', String(!!selected && idsOf(selected).includes(n)))
        button.title =
          pinTitle(k, n) +
          ' · ' +
          (shade || 'unknown') +
          (possible ? ' · confirm by label' : '') +
          (loose
            ? ' · Far end unknown. Click to add it.'
            : n
              ? oldContact(n)
                ? ' · old hole superseded'
                : ' · ' + displayName(p.a === k ? p.b : p.a)
              : '')
        button.onclick = () => {
          if (pinView) return jumpToPad(k)
          if (suppressed) return
          if (loose) return edit(0, k)
          if (!p) return
          $('componentColours').open = false
          checkedOnly = unchecked = hideComplete = false
          if (!active) mount(true)
          browse('all', n)
          $('rig').scrollIntoView({ block: 'start' })
        }
      }
      $('endTally').textContent = free ? free + ' ground ends to trace · B and C' : ''
    }
    function markEnds(marks) {
      for (const [k, c] of Object.entries(pinEnds)) {
        if (marks.has(k) || ignored.has(pins[k].part) || !green) continue
        const {
          xy: [cx, cy],
        } = pins[k]
        const parent = $('donePins')
        symbol(parent, k, tone(c), ['grey', 'white', 'yellow'].includes(c) ? '#111d27' : '#fff', '#304258')
        elSVG(parent, 'circle', {
          cx,
          cy,
          r: 1.19,
          fill: 'none',
          stroke: '#c15a13',
          'stroke-width': 0.28,
          'stroke-dasharray': '.64 .29',
        })
      }
    }
    const contactRows = []
    function setupContacts() {
      setupHeader()
      for (const [name, keys] of spec.readback) {
        const line = document.createElement('div'),
          label = document.createElement('strong')
        label.textContent = name
        line.append(label)
        const contacts = document.createElement('div')
        for (const k of keys) {
          const button = document.createElement('button'),
            dot = document.createElement('i'),
            text = document.createElement('span')
          const pinName = k.split('.')[1]
          button.type = 'button'
          button.dataset.contact = k
          dot.setAttribute('aria-hidden', 'true')
          const pin = document.createElement('b')
          pin.textContent = pinName
          button.append(dot)
          button.append(pin)
          button.append(text)
          contacts.append(button)
          contactRows.push({ k, button, dot, text, name, pinName })
        }
        line.append(contacts)
        $('contactRows').append(line)
      }
    }
    function updateContacts() {
      const byPin = new Map()
      for (const n of actualIds()) {
        const p = get(n)
        if (base.lines[n]?.state === 'park') continue
        for (const k of ends(p)) if (!staleSeat(n, p, k)) byPin.set(k, n)
      }
      pinByKey = byPin
      syncEndPairs()
      syncHeader(byPin)
      syncPins(byPin)
      for (const { k, button, dot, text, name, pinName } of contactRows) {
        const n = byPin.get(k),
          p = n && get(n)
        const shade = padMarks[k] || (p ? p.sleeve : 'open')
        const suppressed = ignored.has(pins[k].part) || (n && !included(n))
        const c = shade !== 'open' ? tone(shade) : 'transparent'
        text.textContent = shade
        dot.style.backgroundColor = c
        button.disabled = pinView ? ignored.has(pins[k].part) : !p || !!suppressed
        button.setAttribute('aria-pressed', String(!!selected && idsOf(selected).includes(n)))
        button.title =
          name +
          ' ' +
          pinName +
          ' · ' +
          shade +
          (p
            ? ' · ' + number(n) + (suppressed ? ' · hidden' : done.has(n) ? ' · connected' : ' · unchecked')
            : '')
        button.onclick = () => {
          if (pinView) return jumpToPad(k)
          if (!p || suppressed) return
          $('componentColours').open = false
          checkedOnly = unchecked = hideComplete = false
          if (!active) mount(true)
          browse('all', n)
          $('rig').scrollIntoView({ block: 'start' })
        }
      }
      for (const item of document.querySelectorAll('[data-go]')) {
        const p = get(Number(item.dataset.go)),
          dot = item.querySelector('.dotkey')
        if (dot?.style && p) dot.style.setProperty('--tone', tone(p.sleeve))
      }
    }
    const areas = {
      Panel: [0, 0, 210, 210],
      White: [75, 88, 66, 42],
      'White GND': [74.9, 88.4, 21.5, 23.5],
      Red: [72, 139, 54, 42],
      Blue: [126, 138, 39, 54],
      Green: [126, 141, 39, 50],
      Probe: [89, 175, 32, 31],
      A: [78, 4, 54, 54],
      B: [158, 144, 34, 64],
      C: [18, 144, 34, 64],
      D: [32, 4, 34, 34],
      'Mic 1': [21, 77, 24, 22],
      'Mic 2': [57, 166, 22, 22],
      OLED: [30, 37, 35, 33],
      SD: [137, 2, 25, 30],
      Amp: [135, 46, 26, 25],
      Speaker: [150, 16, 56, 52],
      RGB: [2, 171, 29, 25],
      Inlet: [134, 183, 25, 24],
      PIO: [179, 93, 26, 24],
    }
    const spots = new Map(),
      settings = new Map(),
      swatches = new Map(),
      knownKeys = new Set([
        ...spec.readback.flatMap(([, ks]) => ks),
        ...Object.values(spec.headers).flatMap((rows) => rows.map((r) => r.k)),
        'a.26',
        'a.28',
        'rgb.D',
      ])
    const padSwatches = new Map()
    const plotPins = { ...pins, ...spec.topHoles }
    const addressKeys = bag(
      Object.keys(plotPins)
        .filter((k) => plotPins[k].address)
        .map((k) => [plotPins[k].address, k]),
    )
    const zoneOf = (k) => plotPins[k].part.replace(/^part/, '')
    let pinView = false,
      pinArea = 'Panel',
      tapped = '',
      holeMarks = {},
      oldBox = null,
      pinByKey = new Map()
    const report = spec.benchReport,
      boardA = report.boardA
    const groupByAddress = new Map(),
      railButtons = [],
      stripsLed = report.stripAdapter
    const railColour = (net) => (net === 'GND' ? '#185967' : '#b33125')
    for (const item of report.powerGroups) {
      for (const letter of item.letters)
        for (let i = item.first; i <= item.last; i++) groupByAddress.set(item.board + ' ' + letter + i, item)
    }
    const powerFor = (k) => groupByAddress.get(pins[k]?.address)
    const tentative = (k) => boardA[k] && boardA[k].status !== 'reported' && !changed(pinByKey.get(k))
    const stripShade = (k) => pinColour(k) || stripsLed[k]?.strip || 'unreported'
    const wireTag = (k) => {
      if (!stripsLed[k]) return ''
      const peer = wireInfo(k).peer
      return (
        stripShade(k) +
        ' → ' +
        ((peer && pinColour(peer)) || stripsLed[k].extension) +
        ' · ' +
        (peer ? nicePin(peer) : stripsLed[k].destination)
      )
    }
    function oldContact(n) {
      return oldSlot(n, spec.lines[n])
    }
    function staleSeat(n, r, k) {
      if (!r || r.fitted || !pins[k]?.address) return false
      if (detached[n] === k) return true
      if (realCable(n, r)) return false
      return !!(
        confirmedPeer(otherPin(r, k)) ||
        report.superseded[n] === pins[k].address ||
        holeMarks[pins[k].address] === 'open' ||
        (bandSignal(k) && !fitsSignal(k, r.signal || r.sig || sigOf(n)))
      )
    }
    function oldSlot(n, r) {
      if (!r || r.fitted) return ''
      return ends(r).find((k) => staleSeat(n, r, k)) || ''
    }
    function wireReport() {
      for (const id of Object.keys(base.lines)) {
        const row = $('wire-' + id)
        if (row) row.dataset.superseded = !logical && oldContact(+id) ? 'yes' : 'no'
      }
      if (!selected || diagram) return
      const r = spec.lines[selected]
      if (!r) return
      const matched = ends(r).find((k) => confirmedPeer(k))
      if (active && matched) {
        $('lineName').textContent = traceName(matched) + ' ↔ ' + traceName(confirmedPeer(matched))
        $('coords').textContent = 'Confirmed endpoints'
        $('note').textContent = 'Both original lead records are kept. Open Pins only to see this pair.'
        $('routeHint').hidden = true
        $('focusMark').replaceChildren()
        return
      }
      const gone = idsOf(selected).map(oldContact).filter(Boolean)
      if (gone.length) {
        const contacts = gone.map((k) => pins[k].address).join(' and ')
        const retiredGround = gone.every(isGround)
        $('note').textContent = retiredGround
          ? contacts +
            ' now belong' +
            (gone.length === 1 ? 's' : '') +
            ' to ground. Old signal positions superseded. The actual hole is still unknown.'
          : contacts + ' superseded by recorded wiring. Actual hole untraced.'
        $('routeHint').hidden = true
        if (!logical) {
          $('lineName').textContent =
            nicePin(ends(r).find((k) => !gone.includes(k)) || r.a) + ' · hole unknown'
          $('coords').textContent = 'Old position · ' + contacts + (retiredGround ? ' · GND' : '')
          $('focusMark').replaceChildren()
        }
      }
      if (isBridge(selected, r)) {
        $('lineName').textContent = ends(r)
          .map((k) => pins[k].address)
          .join(' ↔ ')
        $('coords').textContent = number(selected) + ' · ' + titleCase(r.sleeve) + ' · GND'
        $('note').textContent = r.note || 'Ground jumper. Its two plugs count as one link between strips.'
      }
      const key = ends(r).find((k) => stripsLed[k])
      if (key && !realCable(selected, r)) {
        const t = stripsLed[key]
        $('lineName').textContent = 'RGB strip · ' + t.net + ' to blue board'
        $('coords').textContent = wireTag(key)
        $('note').textContent =
          'The connector changes ' +
          stripShade(key) +
          ' to ' +
          t.extension +
          '. The exact breadboard hole is unknown. The supply block is schematic.'
      }
      const group = ends(r).find((k) => powerFor(k))
      if (!gone.length && !isBridge(selected, r) && group && powerFor(group))
        $('note').textContent =
          pins[group].address + ' belongs to ' + powerFor(group).net + '. ' + $('note').textContent
      const unknown = ends(r).find(tentative)
      if (unknown) $('note').textContent = 'A header position needs confirmation. ' + $('note').textContent
    }
    function powerSurface() {
      for (const g of report.powerGroups) {
        const letters = g.letters.length === 1 ? g.letters : g.letters[0] + '–' + g.letters.at(-1)
        const name = g.board + ' ' + letters + ' · ' + g.first + '–' + g.last
        const b = newButton($('powerJumps'), name, () => locateHole(g.board + ' ' + g.letters[0] + g.first))
        b.className = 'netJump'
        b.style.setProperty('--rail', railColour(g.net))
        const hint = document.createElement('b')
        hint.textContent = g.net
        b.append(hint)
        b.title = g.note
        railButtons.push([b, g])
      }
      const dataButton = newButton($('stripAdapter'), '', () => jumpToPad(wireInfo('rgb.D').peer || 'rgb.D'))
      dataButton.id = 'dinLink'
      dataButton.className = 'stripJump'
      dataButton.title = 'Show A GP14 · RGB strip data input'
      const label = document.createElement('strong')
      label.textContent = 'DIN'
      dataButton.append(label)
      const marker = document.createElement('span')
      marker.id = 'stripData'
      dataButton.append(marker)
      const arrow = document.createElement('span')
      arrow.textContent = '←'
      dataButton.append(arrow)
      const from = document.createElement('span')
      from.id = 'dinSource'
      from.textContent = 'A GP14'
      dataButton.append(from)
      for (const [k, g] of Object.entries(stripsLed)) {
        const b = newButton($('stripAdapter'), '', () => {
          selectZone('RGB', true)
          tapSpot(k)
          save()
        })
        b.title = wireTag(k)
        b.className = 'stripJump'
        const net = document.createElement('strong')
        net.textContent = g.net
        b.append(net)
        for (const c of [g.strip, g.extension]) {
          if (c === g.extension) {
            const arrow = document.createElement('span')
            arrow.textContent = '→'
            b.append(arrow)
          }
          const tag = document.createElement('span'),
            txt = document.createElement('span')
          tag.id = (c === g.strip ? 'strip-' : 'extension-') + k
          addDot(tag, c)
          txt.textContent = titleCase(c)
          tag.append(txt)
          b.append(tag)
        }
      }
      const n = Object.values(boardA).filter((t) => t.status === 'unread').length
      if (n)
        $('guessNote').textContent =
          'A · GP6 and GP5 need a reread. Amber outlines show the provisional alignment on the 5 V side.'
    }
    function syncStrip() {
      const src = wireInfo('rgb.D').peer
      $('dinSource').textContent = src === 'a.14' ? 'A GP14' : src ? nicePin(src) : 'Unknown'
      $('dinLink').title = 'Show ' + $('dinSource').textContent
      for (const k of ['rgb.D', ...Object.keys(stripsLed)]) {
        const el = $(k === 'rgb.D' ? 'stripData' : 'strip-' + k),
          c = pinColour(k)
        el.replaceChildren()
        addDot(el, c)
        const txt = document.createElement('span')
        txt.textContent = c === 'open' ? 'Empty' : c ? titleCase(c) : '?'
        el.append(txt)
        if (stripsLed[k]) {
          const ext = $('extension-' + k),
            peer = wireInfo(k).peer
          const colour = (peer && pinColour(peer)) || stripsLed[k].extension
          ext.replaceChildren()
          addDot(ext, colour)
          const word = document.createElement('span')
          word.textContent = titleCase(colour)
          ext.append(word)
        }
      }
    }
    function annotatePower(k) {
      const p = plotPins[k],
        g = powerFor(k)
      for (const [b, r] of railButtons) b.setAttribute('aria-pressed', String(g === r))
      $('holeRail').textContent = ''
      $('holeRail').dataset.kind = ''
      if (!p) return
      if (g) {
        $('holeRail').textContent = g.net + ' · ' + g.note
        $('holeRail').dataset.kind = g.net === 'GND' ? 'ground' : 'positive'
        $('pinKicker').textContent = 'Breadboard · ' + g.net
        const m = pinColour(k)
        $('pinNote').textContent = m
          ? m === 'open'
            ? 'Marked empty'
            : titleCase(m) + ' wire'
          : 'Individual plug unreported'
      } else if (
        (k === 'a.14' || k === 'rgb.D') &&
        pinByKey.get(k) === 93 &&
        get(93) &&
        ends(get(93)).includes('rgb.D') &&
        ends(get(93)).includes('a.14')
      ) {
        $('pinKicker').textContent = 'RGB strip · data'
        $('pinNote').textContent =
          titleCase(pinColour(k) || 'unreported') + ' · A GP14 → strip DIN · lead 093'
      } else if (k === 'a.22' && pinColour(k) === 'open') {
        $('pinNote').textContent =
          'Empty · optional DAC data.' + (ignored.has('partDAC') ? ' DAC is ignored.' : '')
      } else if (stripsLed[k]) {
        const t = stripsLed[k]
        $('pinKicker').textContent = 'RGB connector · ' + t.net
        const peer = wireInfo(k).peer
        $('pinNote').textContent =
          titleCase(stripShade(k)) +
          ' on strip → ' +
          ((peer && pinColour(peer)) || t.extension) +
          ' at ' +
          (peer ? nicePin(peer) : t.destination + '. Exact hole unknown.')
      } else if (tentative(k)) {
        const e = boardA[k]
        $('pinKicker').textContent = e.status === 'inferred' ? 'A · tentative colour' : 'A · missing reading'
        $('pinNote').textContent =
          e.status === 'inferred'
            ? 'Possibly ' + e.colour + '. Counted back from GP23. Check the printed label.'
            : 'The 5 V side was two readings short. Check GP6 and GP5 by label.'
      } else if (boardA[k] && boardA[k].colour === 'open' && !pinColour(k)) {
        $('pinNote').textContent = 'Reported open.'
      }
    }
    function stripBackdrop(target, k, x, y, vertical) {
      const g = powerFor(k)
      const a = vertical ? 12.4 : 2.24,
        b = vertical ? 2.24 : 12.4
      if (!g) return false
      const pos = g.net !== 'GND'
      const tray = elSVG(target, 'rect', {
        x: x - 1.1,
        y: y - 1.1,
        width: a,
        height: b,
        rx: 0.5,
        fill: pos ? '#ffac80' : '#297381',
        stroke: pos ? '#aa251b' : '#103d4e',
        'stroke-width': 0.16,
        'data-power': g.net,
      })
      rememberBand(k, tray, pos ? '#ffac80' : '#297381', pos ? '#aa251b' : '#103d4e')
      elSVG(tray, 'title', {}, g.net + ' · ' + g.note)
      return true
    }
    function powerOverlay() {
      const target = $('surfaceSpots')
      function block(x, y, w, h, fill) {
        return elSVG(target, 'rect', {
          x,
          y,
          width: w,
          height: h,
          rx: 0.48,
          fill,
          stroke: '#ffffff',
          'stroke-width': 0.13,
          'pointer-events': 'none',
        })
      }
      const label = (x, y, t, ink, s) => vectorText(target, x, y, t, ink, s, true)
      block(78.8, 106.4, 12.7, 4.7, '#185967')
      label(85.15, 108.75, 'GND', '#ffffff', 1.8)
      block(92.6, 106.65, 46.4, 4.45, '#dceae9')
      label(115.95, 108.85, 'WHITE   /   A – W', '#214958', 1.85)
      block(130.55, 139.6, 12.85, 2.48, '#512537')
      label(136.98, 140.82, 'A   +5 V', '#fff', 1.44)
      block(148.34, 139.6, 12.85, 2.48, '#0e404c')
      label(154.76, 140.82, 'A–D  GND', '#fff', 1.44)
      block(12.6, 176.56, 11.4, 2.88, '#f9fcff')
      label(18.3, 178, 'RGB · D', '#142d42', 1.42)
      for (const [k, g] of Object.entries(stripsLed)) {
        const [x, y] = under(pins[k])
        block(x + 1.6, y - 1.44, 11.4, 2.88, '#f9fcff')
        label(x + 3.01, y, '→', '#344957', 1.88)
        elSVG(target, 'circle', {
          cx: x + 5.25,
          cy: y,
          r: 1.08,
          fill: tone(g.extension),
          stroke: '#ffe4d9',
          'stroke-width': 0.16,
        })
        label(x + 9.56, y, g.net, '#142d42', 1.46)
      }
    }

    let bridgeSeats = new Map()
    function isGround(k) {
      return powerFor(k)?.net === 'GND'
    }
    function isBridge(n, p) {
      return n > 1000 && p && done.has(n) && ends(p).every(isGround) && strip(p.a) !== strip(p.b)
    }
    function getBridgeSeats() {
      const seats = new Map()
      for (const [id, p] of Object.entries(edits)) {
        const n = Number(id)
        if (!isBridge(n, p)) continue
        for (const k of ends(p)) seats.set(k, { n, peer: k === p.a ? p.b : p.a, shade: p.sleeve })
      }
      return seats
    }
    function mergedHoles(seats = cableSeats()) {
      const marks = { ...holeMarks }
      for (const [k, m] of seats) marks[pins[k].address] = m.shade
      return marks
    }
    function groundStats(board) {
      const tally = {},
        jumpers = new Set(),
        occupied = new Set(),
        banks = new Set(),
        graph = new Map(),
        unpaired = []
      let unmarked = 0,
        empty = 0,
        leads = 0
      for (const [addr, g] of groupByAddress) {
        if (g.board !== board || g.net !== 'GND') continue
        const k = addressKeys[addr],
          bank = strip(k),
          c = pinColour(k),
          m = bridgeSeats.get(k)
        banks.add(bank)
        if (m && powerFor(m.peer)?.board === board) {
          jumpers.add(m.n)
          occupied.add(k)
          if (!graph.has(bank)) graph.set(bank, new Set())
          graph.get(bank).add(strip(m.peer))
        } else if (!c) unmarked++
        else if (c === 'open') empty++
        else if (c === 'turquoise') unpaired.push(k)
        else {
          leads++
          tally[c] = (tally[c] || 0) + 1
        }
      }
      const seen = new Set(),
        path = []
      let components = 0
      for (const from of [...banks].sort((a, b) => (graph.get(a)?.size || 0) - (graph.get(b)?.size || 0))) {
        if (seen.has(from)) continue
        const stack = [from]
        components++
        while (stack.length) {
          const t = stack.pop()
          if (seen.has(t)) continue
          seen.add(t)
          path.push(pins[strips[t][0]].address.split(' ')[1][0])
          for (const next of graph.get(t) || []) if (!seen.has(next)) stack.push(next)
        }
      }
      const line =
        components === 1 && jumpers.size === banks.size - 1 && [...graph.values()].every((s) => s.size <= 2)
      return {
        leads,
        tally,
        unmarked,
        empty,
        unpaired,
        jumpers: [...jumpers].sort((a, b) => a - b),
        ends: occupied.size,
        banks: banks.size,
        components,
        path: line ? path.join('–') : '',
        total: banks.size * 5,
      }
    }
    function groundSummary(k) {
      const board = isGround(k) ? powerFor(k).board : pinArea === 'Blue' ? 'Blue' : 'White'
      const visible = k ? isGround(k) : ['White GND', 'White', 'Blue', 'Panel'].includes(pinArea)
      $('groundReview').hidden = !visible
      if (!visible) return
      const r = groundStats(board),
        read = report.groundCount
      const blue = board === 'Blue' && read,
        baseline = blue ? Object.values(read.leads).reduce((a, b) => a + b, 0) : 0
      const used = baseline + (blue ? read.links * 2 : 0)
      const individual = blue && r.unmarked === 0
      $('groundBoard').textContent = board + ' · ' + (board === 'White' ? 'A–E 1–5' : 'A–D 6–10') + ' · GND'
      $('groundMarked').textContent = r.total - r.unmarked + ' / ' + r.total + ' read'
      if (blue) $('groundMarked').textContent = r.total - r.unmarked + ' / ' + r.total + ' mapped'
      const stats = $('groundStats'),
        colours = $('groundColours'),
        links = $('groundLinks')
      stats.replaceChildren()
      colours.replaceChildren()
      links.replaceChildren()
      const cards =
        blue && !individual
          ? [
              [baseline, 'Leads counted'],
              [read.links, 'Jumpers'],
              [r.total - used, 'Free holes'],
            ]
          : [
              [r.leads, 'Lead ends'],
              [r.jumpers.length, 'Jumpers'],
              [r.unmarked, 'Unmarked'],
            ]
      for (const [num, label] of cards) {
        const tag = document.createElement('span'),
          count = document.createElement('b'),
          text = document.createElement('small')
        count.textContent = String(num)
        text.textContent = label
        tag.append(count)
        tag.append(text)
        stats.append(tag)
      }
      for (const [c, num] of Object.entries(blue && !individual ? read.leads : r.tally).sort(
        (a, b) => b[1] - a[1],
      )) {
        const tag = document.createElement('span'),
          text = document.createElement('span')
        addDot(tag, c)
        text.textContent = num + ' ' + c
        tag.append(text)
        colours.append(tag)
      }
      $('groundPath').textContent = r.jumpers.length
        ? r.components === 1
          ? 'All ' + r.banks + ' strips linked' + (r.path ? ' · ' + r.path : '')
          : r.components + ' separate groups recorded'
        : ''
      if (blue && !individual) {
        $('groundPath').textContent =
          ($('groundPath').textContent ? $('groundPath').textContent + '. ' : '') +
          r.leads +
          ' of ' +
          baseline +
          ' lead ends located. ' +
          r.jumpers.length +
          ' of ' +
          read.links +
          ' short jumpers located.'
      }
      for (const [src, m] of bridgeSeats) {
        if (powerFor(src)?.board !== board || powerFor(m.peer)?.board === board) continue
        const label = nicePin(src) + ' ↔ ' + nicePin(m.peer)
        const b = numberedButton(links, label, m.shade, () => locateHole(nicePin(k === src ? m.peer : src)))
        b.title = label + ' · one lead end on each board'
        b.setAttribute('aria-pressed', String(src === k))
      }
      for (const n of r.jumpers) {
        const p = get(n),
          label = ends(p)
            .map((t) => pins[t].address.split(' ')[1])
            .join(' ↔ ')
        const b = numberedButton(links, label, p.sleeve, () => {
          const key = tapped === p.a ? p.b : p.a
          locateHole(pins[key].address)
        })
        b.title =
          number(n) +
          ' · ' +
          ends(p)
            .map((t) => pins[t].address)
            .join(' ↔ ')
        b.setAttribute('aria-pressed', String(ends(p).includes(k)))
      }
      const notes = []
      if (r.ends)
        notes.push(r.ends + ' short jumper ends excluded. The Blue–White link counts once on each board.')
      if (r.unpaired.length) notes.push(r.unpaired.length + ' turquoise ends await pairing.')
      if (r.empty) notes.push(r.empty + ' marked empty.')
      if (!blue && !r.ends && !r.unpaired.length && !r.empty)
        notes.push('Mark short links in turquoise, then pair their ends.')
      const other = board === 'Blue' ? 'White' : 'Blue',
        q = groundStats(other)
      if (read && other === 'Blue')
        notes.push('Blue has eight leads including one black link to White, plus three local jumpers.')
      else
        notes.push(
          other +
            (q.leads || q.ends || q.unpaired.length ? ' has ' + q.leads + ' lead ends.' : ' still to count.'),
        )
      const brown = ['d.GND', 'amp.GND', 'in.G', 'pio.GND', 'rgb.G'].filter(
        (t) => wireTintAtHole(t) === 'brown' && visiblePad(t) && wireInfo(t).p && done.has(wireInfo(t).n),
      )
      const whiteTally = board === 'Blue' ? q : r,
        blueTally = board === 'Blue' ? r : q
      const observed =
        (whiteTally.tally.brown || 0) +
        Math.max(blueTally.tally.brown || 0, blueTally.unmarked ? read?.leads.brown || 0 : 0)
      $('groundDelta').textContent =
        brown.length > observed
          ? 'Check the brown returns. ' +
            brown.length +
            ' component ends, ' +
            observed +
            ' counted across both ground groups. A direct connection or colour change could explain this.'
          : ''
      if (blue && !individual && (r.leads || r.jumpers.length)) {
        notes.push(
          'Located · ' +
            (Object.entries(r.tally)
              .map(([c, n]) => n + ' ' + c)
              .join(', ') || 'no individual leads') +
            '.',
        )
        if (
          r.jumpers.length > read.links ||
          Object.entries(r.tally).some(([c, n]) => n > (read.leads[c] || 0))
        )
          notes.push('Some mapped colours or links exceed the original count. Check the positions.')
      }
      $('groundOther').textContent = notes.join(' ')
    }
    function showBridge(n) {
      switchPins(false)
      checkedOnly = unchecked = hideComplete = false
      if (!active) mount(true)
      browse('sigGround', n)
    }
    function groundSelection(k) {
      groundSummary(k)
      if (!plotPins[k]?.address) return
      const m = bridgeSeats.get(k),
        ordinary = !m
      $('holeBlank').hidden = $('holeClear').hidden = !ordinary
      $('groundLinkEditor').hidden = true
      $('holeHint').textContent = 'Hole marks leave the cable routes and checkmarks unchanged.'
      if (m) {
        const addr = pins[m.peer].address,
          cross = powerFor(k).board !== powerFor(m.peer).board,
          short = cross ? addr : addr.split(' ')[1]
        $('holeHint').textContent =
          'A colour change applies to the whole jumper. Open the lead to move or remove it.'
        $('pinNote').textContent = titleCase(m.shade) + ' · ' + number(m.n) + ' ↔ ' + addr
        $('holeRail').textContent = (cross ? 'Ground link' : 'Ground jumper') + ' · both plugs recorded'
        const [cx, cy] = under(pins[m.peer])
        elSVG($('pinCursor'), 'circle', {
          cx,
          cy,
          r: 1.21,
          fill: 'none',
          stroke: '#ffb116',
          'stroke-width': 0.26,
          'stroke-dasharray': '.54 .26',
        })
        $('groundLinkEditor').hidden = false
        $('groundTarget').hidden = true
        $('jumpOther').hidden = false
        $('jumpOther').textContent = 'Go to ' + short
        $('jumpOther').onclick = () => locateHole(addr)
        $('joinGround').textContent = 'View ' + number(m.n)
        $('joinGround').onclick = () => showBridge(m.n)
      } else if (isGround(k) && pinColour(k) === 'turquoise') {
        const r = groundStats(powerFor(k).board)
        const options = r.unpaired.filter((t) => strip(t) !== strip(k))
        $('holeHint').textContent = 'Mark both ends of a short jumper turquoise to pair them.'
        if (!options.length) return
        $('groundLinkEditor').hidden = false
        $('jumpOther').hidden = true
        $('groundTarget').hidden = false
        $('groundTarget').innerHTML = options
          .map((t) => '<option value="' + htm(t) + '">' + htm(pins[t].address) + '</option>')
          .join('')
        $('groundTarget').value = options[0]
        $('joinGround').textContent = 'Add jumper'
        $('joinGround').onclick = () => pairGround(k, $('groundTarget').value)
      }
    }
    function pairGround(a, b) {
      if (!isGround(a) || !isGround(b) || powerFor(a).board !== powerFor(b).board || strip(a) === strip(b))
        return
      if ([a, b].some((k) => pinColour(k) !== 'turquoise' || bridgeSeats.has(k))) return
      rebuild()
      if ([a, b].some((k) => occupied[k]?.length)) {
        $('holeHint').textContent = 'One hole already has a saved cable. Check it in My bench first.'
        return
      }
      const n = nextId
      const p = checkRow(
        {
          a,
          b,
          sleeve: 'turquoise',
          name: 'Ground jumper',
          note: 'Short link between ground strips.',
          stage: 3,
          signal: 'sigGround',
        },
        n,
      )
      track()
      edits = { ...edits, [n]: p }
      done.add(n)
      nextId = n + 1
      holeMarks = { ...holeMarks }
      delete holeMarks[pins[a].address]
      delete holeMarks[pins[b].address]
      const keep = selected
      if (active) {
        mount(true)
        selected = keep
      }
      refresh()
      save()
    }

    let bands = {},
      detached = {},
      seatIndex = new Map(),
      chooser = null,
      editBandShade = 'turquoise',
      bandKey = ''
    const bandRects = new Map(),
      bandButtons = new Map()
    const nicePin = (k) => plotPins[k]?.address || displayName(k)
    const otherPin = (r, k) => (r.a === k ? r.b : r.a)
    const signalText = (s) => (s && base.groups[s]?.name) || ''
    const bandSignals = {
      sigU01: 'blue',
      sigU03: 'orange',
      sigU05: 'orange',
      sigU09: 'yellow',
      sigU11: 'purple',
      sigU13: 'blue',
      sigU15: 'green',
      sigD3: 'grey',
      sigOSDA: 'blue',
      sigOSCL: 'orange',
      sigL02: 'orange',
      sigL04: 'yellow',
      sigMicData: 'purple',
      sigSCK: 'orange',
      sigGround: 'black',
      sigV3A: 'red',
      sigFive: 'red',
      sigVBUS: 'red',
      sigIO: 'yellow',
      sigCK: 'orange',
      sigGP26: 'white',
      sigGP28: 'grey',
    }
    const realShade = (c) => typeof c === 'string' && (allowed(palette, c) || /^#[0-9a-f]{6}$/i.test(c))
    const stripTitle = (key) => {
      const a = plotPins[key]?.address
      if (!a) return ''
      const [board, ref] = a.split(' ')
      return board + ' ' + ref[0] + (+ref.slice(1) <= 5 ? '1–5' : '6–10')
    }
    function bandSignal(k) {
      const g = powerFor(k)
      return g ? (g.net === 'GND' ? 'sigGround' : 'sigFive') : bands[strip(k)]?.signal || ''
    }
    function fitsSignal(k, signal) {
      const s = bandSignal(k)
      return (
        !!s && (s === signal || (s === 'sigFive' && signal === 'sigVBUS' && powerFor(k)?.board === 'Blue'))
      )
    }
    function bandLabel(k) {
      const m = bands[strip(k)],
        s = bandSignal(k)
      return m?.name || powerFor(k)?.net || signalText(s)
    }
    function realCable(n, r = get(n)) {
      return !!(r && (!base.lines[n] || r.fitted || !exact(r, base.lines[n])))
    }
    function cableSeats() {
      const m = new Map()
      for (const [id, p] of Object.entries(edits)) {
        const n = +id
        if (!p || !done.has(n) || !realCable(n, p)) continue
        for (const k of ends(p)) {
          if (!pins[k].address || oldSlot(n, p) === k) continue
          const peer = otherPin(p, k)
          m.set(k, { n, peer, shade: p.tip?.[k] || stripsLed[peer]?.extension || p.sleeve })
        }
      }
      return m
    }
    function validBands(d, changes) {
      const input = d.stripLabels || {},
        labels = {},
        free = {}
      for (const [code, m] of Object.entries(input)) {
        assert(
          allowed(strips, code) &&
            m &&
            realShade(m.colour) &&
            typeof m.name === 'string' &&
            typeof m.signal === 'string' &&
            (!m.signal || spec.signalKeys.includes(m.signal)),
          'Unknown strip, colour or signal.',
        )
        labels[code] = { colour: m.colour, name: plain(m.name, 48), signal: m.signal }
      }
      for (const [id, k] of Object.entries(d.untraced || {})) {
        const n = +id
        assert(
          Number.isInteger(n) &&
            String(n) === id &&
            allowed(base.lines, id) &&
            typeof k === 'string' &&
            allowed(pins, k) &&
            pins[k].address &&
            ends(base.lines[n]).includes(k),
          'Unknown reference hole.',
        )
        free[n] = k
      }
      return { stripLabels: labels, untraced: free }
    }
    function bandState() {
      return {
        ...(Object.keys(bands).length ? { stripLabels: bands } : {}),
        ...(Object.keys(detached).length ? { untraced: detached } : {}),
      }
    }
    function rememberBand(k, rect, bg, border) {
      bandRects.set(strip(k), { k, rect, bg, border })
    }
    function renderBands() {
      const rows = $('bandRows')
      rows.replaceChildren()
      const marked = []
      for (const [code, { k, rect, bg, border }] of bandRects) {
        const b = bands[code],
          fill = b ? tone(b.colour) : bg
        rect.setAttribute('fill', fill)
        rect.setAttribute('stroke', b ? '#405764' : border)
        rect.setAttribute('stroke-width', b ? 0.13 : 0.16)
        rect.setAttribute('fill-opacity', b ? 0.78 : 1)
        if (b) marked.push([code, k, b])
      }
      $('bandCount').textContent = 'My strip labels · ' + marked.length
      $('bandIndex').hidden = !marked.length
      for (const [, k, m] of marked.sort((a, b) =>
        nicePin(a[1]).localeCompare(nicePin(b[1]), 'en', { numeric: true }),
      )) {
        const label = stripTitle(k) + ' · ' + (bandLabel(k) || titleCase(m.colour))
        numberedButton(rows, label, m.colour, () => locateHole(nicePin(k)))
      }
    }
    function editShade(c) {
      editBandShade = c
      for (const [name, b] of bandButtons) b.setAttribute('aria-pressed', String(name === c))
      $('bandCustom').value = tone(c)
    }
    function openBand(k) {
      const box = $('bandEditor'),
        p = plotPins[k]
      box.hidden = !p?.address
      if (bandKey !== k || !p?.address) {
        box.open = false
        bandKey = k
      }
      if (!p?.address) return
      const code = p.strip,
        m = bands[code],
        g = powerFor(k)
      $('bandTitle').textContent = stripTitle(k) + (bandLabel(k) ? ' · ' + bandLabel(k) : '')
      $('bandDot').style.backgroundColor = m ? tone(m.colour) : bandRects.get(code)?.bg || '#dce5eb'
      $('bandExplain').textContent = g
        ? 'This group was recorded as ' + g.net + '. You can change its colour or add a label.'
        : 'A signal and matching cable colours help suggest the other ends.'
      $('bandSignal').value = bandSignal(k)
      $('bandSignal').disabled = !!g
      $('bandName').value = m?.name || ''
      $('bandReset').disabled = !m
      editShade(m?.colour || (g ? (g.net === 'GND' ? 'black' : 'red') : 'turquoise'))
    }
    function saveBand(reset) {
      const k = tapped,
        p = plotPins[k],
        code = p?.strip
      if (!p?.address) return
      const signal = $('bandSignal').value,
        name = plain($('bandName').value, 48)
      if (!reset && (!realShade(editBandShade) || (signal && !spec.signalKeys.includes(signal)))) return
      track()
      bands = { ...bands }
      if (reset) delete bands[code]
      else bands[code] = { colour: editBandShade, name, signal }
      $('bandEditor').open = false
      refreshAssignment()
    }
    function setupBands() {
      const signals = [...new Set([...Object.keys(bandSignals), ...spec.signalKeys])]
      $('bandSignal').innerHTML = options(['', ...signals], '', (k) =>
        k ? signalText(k) : 'Colour or label only',
      )
      $('bandSignal').onchange = () => {
        const signal = $('bandSignal').value
        if (allowed(bandSignals, signal)) editShade(bandSignals[signal])
      }
      for (const c of Object.keys(palette)) {
        const btn = newButton($('bandColours'), '', () => editShade(c))
        btn.title = titleCase(c)
        btn.setAttribute('aria-label', titleCase(c) + ' strip')
        btn.style.setProperty('--sw', tone(c))
        btn.append(document.createElement('i'))
        bandButtons.set(c, btn)
      }
      const input = document.createElement('input')
      input.type = 'color'
      input.id = 'bandCustom'
      input.setAttribute('aria-label', 'Custom strip colour')
      input.title = 'Custom strip colour'
      input.oninput = () => editShade(input.value)
      $('bandColours').append(input)
      $('bandApply').onclick = () => saveBand(false)
      $('bandReset').onclick = () => saveBand(true)
    }
    function showStripReview(k) {
      const panel = $('stripReview'),
        box = $('stripCards')
      panel.hidden = !!k || !['Red', 'Blue', 'White'].includes(pinArea)
      if (panel.hidden) return
      box.replaceChildren()
      $('stripHead').textContent =
        pinArea === 'Red'
          ? 'Red · signal strips'
          : pinArea === 'Blue'
            ? 'Blue · power only'
            : 'White · signal strips'
      const traces = []
      const ordered = [...bandRects].sort((a, b) => {
        const rank = (x) =>
          (+nicePin(x[1].k).split(' ')[1].slice(1) > 5 ? 40 : 0) + nicePin(x[1].k).split(' ')[1].charCodeAt(0)
        return rank(a) - rank(b)
      })
      for (const [code, item] of ordered) {
        const t = item.k
        if (zoneOf(t) !== pinArea || (!bandSignal(t) && !bands[code])) continue
        if (isGround(t) && !bands[code]) continue
        const keys = (strips[code] || [])
          .filter((key) => realShade(pinColour(key)))
          .sort((a, b) => nicePin(a).localeCompare(nicePin(b), 'en', { numeric: true }))
        const plugs = keys.map((x) => nicePin(x).split(' ')[1])
        const line = document.createElement('div'),
          label = document.createElement('strong')
        label.textContent = bandLabel(t) || stripTitle(t)
        line.append(label)
        const contacts = document.createElement('div')
        for (const [i, p] of plugs.entries()) {
          const btn = numberedButton(contacts, p, pinColour(keys[i]), () => goEnd(keys[i]))
          btn.title = nicePin(keys[i]) + ' · ' + pinColour(keys[i]) + ' · ' + bandLabel(t)
        }
        if (!plugs.length) {
          const read = readingAt(t),
            btn = newButton(contacts, '', () => goEnd(t))
          const tag = document.createElement('span')
          tag.textContent = stripTitle(t).split(' ')[1]
          btn.append(tag)
          if (read && !read.positions) {
            for (const c of read.colours) addDot(btn, c)
            btn.title = describeRead(read) + ' · order unknown'
          }
        }
        line.append(contacts)
        box.append(line)
        for (const x of keys) {
          const peers = groupMatches(x)
          if (peers.length === 1 && groupMatches(peers[0]).length === 1) traces.push([x, peers[0]])
        }
      }
      if (traces.length) {
        const hint = noteLine(box, 'Unique colour matches · review')
        hint.className = 'hintMatches'
        for (const [x, y] of traces)
          numberedButton(box, nicePin(x).split(' ')[1] + ' → ' + nicePin(y), pinColour(x), () => goEnd(x))
      }
      if (!box.children.length) {
        panel.hidden = true
        return
      }
      $('stripBlurb').textContent =
        pinArea === 'Red'
          ? 'The original plan paired Red with C. Swapping the two ends of a pair on one strip leaves the same connection.'
          : pinArea === 'Blue'
            ? 'Blue A1 carries the LED feed. Trace the remaining 5 V leads by endpoint.'
            : 'Pick a plug to review its other end.'
    }
    function readingAt(k) {
      const read = report.stripReadings?.[strip(k)]
      return read && read.signal === bandSignal(k) ? read : null
    }
    function describeRead(read) {
      const count = {}
      for (const c of read.colours) count[c] = (count[c] || 0) + 1
      return (
        (read.inferredCount ? 'Inferred · ' : 'Count only · ') +
        Object.entries(count)
          .map(([c, n]) => n + ' ' + c)
          .join(', ')
      )
    }
    function possibleStripEnds(k) {
      return [...pinByKey.keys()].filter(
        (t) =>
          isPad(t) &&
          visiblePad(t) &&
          fitsSignal(k, signalOf(t)) &&
          realShade(pinColour(t)) &&
          done.has(pinByKey.get(t)) &&
          !wireInfo(t).known,
      )
    }
    function isFeed(k) {
      return k === addressKeys['Red E8'] && bandSignal(k) === 'sigV3A'
    }

    const isPad = (k) => !!pins[k] && !pins[k].address && !['partRole', 'partSupply'].includes(pins[k].part)
    const areaFor = (k) => ({ Mic: 'Mic 1', Mic2: 'Mic 2', Strip: 'RGB', Hub: 'PIO' })[zoneOf(k)] || zoneOf(k)
    const visiblePad = (k) =>
      !!k && spots.has(k) && (!ignored.has(plotPins[k].part) || plotPins[k].part === 'partGreen')
    function wireInfo(k) {
      const n = pinByKey.get(k),
        p = n && get(n)
      if (!n || !p || staleSeat(n, p, k) || base.lines[n]?.state === 'park' || !included(n))
        return { k, n: 0, p: null, peer: '', known: false }
      const match = confirmedPeer(k)
      if (match) return { k, n, p, known: true, partial: false, peer: match, confirmed: true }
      const peer = otherPin(p, k)
      const partial = oldSlot(n, p) === peer && realCable(n, p)
      const known = !partial && (realCable(n, p) || (isPad(k) && isPad(peer)))
      return {
        k,
        n,
        p,
        known,
        partial,
        peer: oldSlot(n, p) === peer || pins[peer].part === 'partSupply' ? '' : peer,
      }
    }
    function signalOf(k) {
      if (plotPins[k]?.address) return bandSignal(k)
      if (pinEnds[k]) return 'sigGround'
      const w = wireInfo(k)
      return w.p?.signal || ''
    }
    function wireTintAtHole(k) {
      return stripsLed[k]?.extension || pinColour(k)
    }
    function groupMatches(k) {
      const hole = !!plotPins[k]?.address,
        info = wireInfo(k)
      if (info.partial && isFeed(k))
        return [...(strips[strip(addressKeys['White P1'])] || [])].filter(
          (x) => bandSignal(x) === 'sigV3A' && pinColour(x) === pinColour(k) && !seatIndex.has(x),
        )
      if (info.known || seatIndex.has(k)) return []
      const c = hole ? pinColour(k) : wireTintAtHole(k),
        signal = signalOf(k)
      if (!signal || !realShade(c) || (hole && c === 'turquoise' && isGround(k))) return []
      if (!hole && !(pinEnds[k] || (info.p && done.has(info.n)))) return []
      const result = []
      if (hole) {
        if (
          strip(k) === strip(addressKeys['White P1']) &&
          wireInfo(addressKeys['Red E8']).partial &&
          c === pinColour(addressKeys['Red E8']) &&
          signal === 'sigV3A'
        )
          result.push(addressKeys['Red E8'])
        for (const t of new Set([...pinByKey.keys(), ...Object.keys(pinEnds)])) {
          if (!isPad(t) || !visiblePad(t)) continue
          const link = wireInfo(t)
          if (link.known || !(pinEnds[t] || (link.p && done.has(link.n))) || !fitsSignal(k, signalOf(t)))
            continue
          const shade = wireTintAtHole(t)
          if (realShade(shade) && tone(shade).toLowerCase() === tone(c).toLowerCase()) result.push(t)
        }
      } else {
        for (const [a, shade] of Object.entries(holeMarks)) {
          const t = addressKeys[a]
          if (
            !visiblePad(t) ||
            seatIndex.has(t) ||
            (shade === 'turquoise' && isGround(t)) ||
            !fitsSignal(t, signal)
          )
            continue
          if (realShade(shade) && tone(shade).toLowerCase() === tone(c).toLowerCase()) result.push(t)
        }
      }
      return result
    }
    function linkedPeers(k) {
      const w = wireInfo(k),
        found = new Map()
      if (!w.p) return found
      const hole = plotPins[k].address ? k : w.peer && pins[w.peer].address ? w.peer : ''
      if (hole) {
        for (const t of strips[strip(hole)] || []) {
          if (t === hole) continue
          const o = wireInfo(t)
          if (
            o.peer &&
            visiblePad(o.peer) &&
            o.n !== w.n &&
            o.known &&
            w.known &&
            done.has(o.n) &&
            done.has(w.n)
          )
            found.set(o.peer, 'On this strip')
        }
      }
      if (!w.known && isPad(k) && base.lines[w.n]) {
        const src = base.lines[w.n],
          keys = new Set(ends(src).map(strip).filter(Boolean))
        for (const [id, p] of Object.entries(base.lines)) {
          const n = Number(id)
          if (n === w.n || !included(n) || !get(n) || !done.has(n)) continue
          if (!ends(p).some((x) => keys.has(strip(x)))) continue
          for (const t of ends(p))
            if (isPad(t) && visiblePad(t) && t !== k && !found.has(t) && !wireInfo(t).known)
              found.set(t, 'Planned signal')
        }
      }
      return found
    }
    function goEnd(k) {
      if (!visiblePad(k)) return
      if (plotPins[k].address) locateHole(nicePin(k))
      else jumpToPad(k)
    }
    function noteLine(parent, s) {
      const p = document.createElement('p')
      p.textContent = s
      parent.append(p)
      return p
    }
    function shortList(el, name, total) {
      if (total < 2) return el
      const d = document.createElement('details'),
        caption = document.createElement('summary'),
        items = document.createElement('div')
      caption.textContent = name + ' · ' + total
      d.append(caption)
      d.append(items)
      el.append(d)
      return items
    }
    function targetSummary(k) {
      const info = $('targetBox'),
        via = $('targetVia'),
        suggest = $('matchList')
      via.replaceChildren()
      suggest.replaceChildren()
      info.hidden = !k || !visiblePad(k)
      if (info.hidden) return
      const { n, p, peer, known, partial } = wireInfo(k),
        here = pinColour(k),
        hole = !!plotPins[k].address
      const name = $('targetName'),
        tag = $('targetTag'),
        jump = $('targetJump'),
        change = $('targetEdit')
      const muted = p && (!done.has(n) || here === 'open'),
        ref = !!p && !known,
        shown = visiblePad(peer)
      const suggested = groupMatches(k)
      info.dataset.source = ref ? 'plan' : 'record'
      tag.replaceChildren()
      if (realShade(here)) addDot(tag, here)
      const t = document.createElement('span')
      const state = known
        ? muted
          ? 'Saved route · check status'
          : realCable(n, p)
            ? 'Recorded end'
            : 'Saved connection'
        : peer
          ? 'Proposed end'
          : p || (here && here !== 'open')
            ? 'Other end untraced'
            : 'No lead recorded'
      t.textContent = (n ? number(n) + ' · ' : '') + state
      tag.append(t)
      const g = bandLabel(k)
      name.textContent = partial
        ? 'White P1–5 · hole unknown'
        : peer
          ? nicePin(peer)
          : stripsLed[k]
            ? stripsLed[k].destination + ' · hole unknown'
            : signalText(signalOf(k)) || g || 'Choose an end'
      jump.hidden = !shown
      jump.textContent = known ? 'Go to other end' : 'View proposal'
      jump.onclick = () => goEnd(peer)
      change.textContent = known
        ? 'Change target'
        : p && peer
          ? 'Set actual end'
          : p || realShade(here)
            ? 'Set target'
            : 'Add cable'
      change.onclick = () => startTarget(k, '')
      if (!guessAt(k) && peer && ref && hole && realShade(here))
        noteLine(via, 'The proposed hole assignment is unconfirmed.')
      if (peer && known && pins[peer].address && bandLabel(peer))
        noteLine(via, bandLabel(peer) + ' · ' + stripTitle(peer))
      if (!guessAt(k) && !partial && !peer && p && oldSlot(n, p))
        noteLine(via, 'The earlier hole is retired. Choose the actual position.')
      if (hole && known && here !== pinColour(peer) && realShade(pinColour(peer)))
        noteLine(via, 'Colour at the other end · ' + pinColour(peer))
      if (partial) noteLine(via, 'Red E8 is recorded. Set the target when you trace the main feed.')
      const read = hole ? readingAt(k) : null
      if (read) {
        if (!read.positions) noteLine(via, describeRead(read))
        noteLine(via, read.note)
      }
      if (hole && !read && bandLabel(k)?.includes('UART?'))
        noteLine(via, 'UART is a working guess. Check direction against the probe.')
      const others = linkedPeers(k)
      if (sdIndex[k] || [69, 70, 71, 72, 142, 143, 144, 145].includes(n)) {
        for (const [q, where] of others) if (where === 'Planned signal') others.delete(q)
      }
      const tray = shortList(via, 'Other pins on the signal', others.size)
      for (const [other, label] of others)
        numberedButton(tray, label + ' · ' + nicePin(other), pinColour(other), () => goEnd(other))
      if (suggested.length) {
        const only = suggested.length === 1 && groupMatches(suggested[0]).length === 1
        noteLine(
          suggest,
          only
            ? 'One colour and signal match. Review before saving.'
            : 'Possible matches. Pick one to review.',
        )
        const wrap = shortList(suggest, 'Matching ends', suggested.length)
        for (const other of suggested)
          numberedButton(wrap, 'Review · ' + nicePin(other), pinColour(other) || here, () =>
            startTarget(k, other),
          )
      } else if (!known && !partial && realShade(here) && signalOf(k)) {
        const recorded = [...bandRects.values()].filter((e) => fitsSignal(e.k, signalOf(k)))
        if (!hole && recorded.length && recorded.length < 5) {
          const choices = shortList(suggest, 'Signal strips', recorded.length)
          for (const v of recorded) newButton(choices, stripTitle(v.k) + ' · inspect', () => goEnd(v.k))
        } else if (!guessAt(k) && hole && !isGround(k))
          noteLine(suggest, 'No matching free lead with this colour and signal yet.')
      }
      if (!p && !realShade(here) && hole) {
        name.textContent = here === 'open' ? 'Empty hole' : g || 'Tap a colour to record this hole.'
        if (!here && read && !read.positions) {
          const pads = possibleStripEnds(k)
          if (pads.length) {
            const targets = shortList(suggest, 'Pins on this signal', pads.length)
            for (const t of pads) numberedButton(targets, nicePin(t), pinColour(t), () => goEnd(t))
          }
        }
      }
      if (!p && !realShade(here) && !hole) {
        name.textContent = here === 'open' ? 'Empty pad' : 'Unreported pad'
      }
    }
    const allBoards = ['White', 'Red', 'Blue', 'Green']
    function groupChoices() {
      return Object.keys(areas).filter(
        (a) =>
          !['Panel', 'White GND'].includes(a) &&
          [...spots.keys()].some((k) => areaFor(k) === a && visiblePad(k)),
      )
    }
    function showBoard(name, pre = '') {
      const bread = allBoards.includes(name)
      $('targetBoard').value = name
      $('targetRef').hidden = !bread
      $('targetPad').hidden = bread
      $('targetRef').value = bread && pre ? nicePin(pre).split(' ')[1] : ''
      if (!bread) {
        const keys = [...spots.keys()].filter((k) => areaFor(k) === name && visiblePad(k))
        $('targetPad').innerHTML = options(['', ...keys], pre, (k) => (k ? nicePin(k) : 'Choose pin'))
        $('targetPad').value = pre
      }
    }
    function closeTarget() {
      if (!chooser) return
      chooser = null
      $('targetPicker').hidden = true
      $('targetActive').hidden = true
      $('rig').dataset.targeting = $('pinInspector').dataset.targeting = 'no'
    }
    function cancelTarget() {
      if (!chooser) return
      const { src, area, box } = chooser
      closeTarget()
      selectZone(area, true)
      setBox(box)
      tapSpot(src)
      save()
    }
    function startTarget(src, dest) {
      const w = wireInfo(src)
      const srcArea = areaFor(src),
        current = w.peer && visiblePad(w.peer) ? areaFor(w.peer) : ''
      const initial = dest
        ? areaFor(dest)
        : w.partial
          ? 'White'
          : current || (allBoards.includes(srcArea) ? 'A' : 'White')
      chooser = { src, area: pinArea, box: view.slice(), next: '' }
      $('bandEditor').open = false
      $('targetPicker').hidden = false
      $('targetActive').hidden = false
      $('rig').dataset.targeting = $('pinInspector').dataset.targeting = 'yes'
      $('pinInspector').scrollTop = 0
      $('fixedPin').textContent = nicePin(src) + (w.n ? ' · ' + number(w.n) : '')
      $('targetFrom').textContent = 'From ' + nicePin(src) + ' · tap a destination, then save'
      $('targetBoard').innerHTML = options(groupChoices(), initial, (x) => x)
      showBoard(initial)
      selectZone(initial, true)
      previewTarget(dest || '', false)
    }
    function chooseOnMap(k) {
      if (!chooser || !visiblePad(k)) return
      const area = areaFor(k)
      showBoard(area, k)
      if (
        pinArea === 'Panel' ||
        (area !== pinArea && !(pinArea === 'White GND' && area === 'White' && isGround(k)))
      )
        selectZone(area, true)
      previewTarget(k, false)
    }
    function remainingTip(p, k) {
      if (!p) return ''
      return p.tip?.[k] || stripsLed[otherPin(p, k)]?.extension || p.sleeve
    }
    function targetProposal(src, dest) {
      if (!visiblePad(src) || !visiblePad(dest)) return { error: 'Choose a visible pin or hole.' }
      if (src === dest) return { error: 'Pick a different contact for the other end.' }
      const a = wireInfo(src),
        b = wireInfo(dest),
        srcHole = !!pins[src].address,
        dstHole = !!pins[dest].address
      let anchor = src,
        other = dest,
        w = a
      if (srcHole && !a.known && !a.partial && (!dstHole || b.known || b.partial)) {
        if (b.known && b.peer !== src)
          return {
            error:
              nicePin(dest) + ' already has a saved cable. Change the target from that pin to keep it fixed.',
          }
        anchor = dest
        other = src
        w = b
      }
      if (srcHole && !a.known && !a.partial && dstHole && !b.known && !b.partial) w = { n: 0, p: null }
      const n = w.n || nextId,
        old = w.p,
        previous = old ? otherPin(old, anchor) : ''
      const warn = [],
        retire = {}
      if ((a.partial && !dstHole) || (b.partial && !srcHole))
        return { error: 'This link runs between two breadboard strips. Choose the hole on the other strip.' }
      if (!old && nextId > 99999) return { error: 'No cable IDs left.' }
      if (base.lines[n]?.state === 'park') return { error: 'Choose a fitted cable.' }
      for (const k of [src, dest]) {
        const z = wireInfo(k)
        if (z.n && z.n !== n) {
          if (z.known || z.partial || !pins[k].address)
            return { error: nicePin(k) + ' is used by ' + number(z.n) + '. Its existing lead has been kept.' }
          retire[z.n] = k
          warn.push(
            'Replaces the proposed hole for ' +
              number(z.n) +
              '. That lead keeps its check and will need tracing.',
          )
        }
      }
      const oldShade = old?.sleeve,
        first = pinColour(anchor),
        second = pinColour(other)
      let colour = realShade(first) ? first : oldShade || (realShade(second) ? second : 'grey')
      const bothGround = isGround(src) && isGround(dest)
      if (bothGround && !old && !realShade(first) && !realShade(second)) colour = 'turquoise'
      let signal = old?.signal || signalOf(anchor) || signalOf(other)
      const p = old
        ? { ...old, [old.a === anchor ? 'b' : 'a']: other }
        : {
            a: anchor,
            b: other,
            stage: bothGround || signal === 'sigGround' ? 3 : 1,
            name: bothGround ? 'Ground jumper' : 'Added cable',
            signal: signal || '',
            note: '',
          }
      p.fitted = true
      p.sleeve = colour
      delete p.tip
      for (const k of [anchor, other]) {
        if (!pins[k].address) continue
        const shade = pinColour(k)
        if (realShade(shade) && shade !== remainingTip(p, k)) {
          ;(p.tip ??= {})[k] = shade
          warn.push('Keeping ' + shade + ' at ' + nicePin(k) + ' and ' + colour + ' at the other end.')
        }
        const band = bandSignal(k)
        if (band && signal && !fitsSignal(k, signal))
          warn.push(
            'Check the labels. ' +
              nicePin(k) +
              ' is ' +
              signalText(band) +
              ' and the lead is ' +
              signalText(signal) +
              '.',
          )
      }
      if (strip(src) && strip(src) === strip(dest))
        return { error: 'These holes already share a strip. Pick a different strip.' }
      if (!old && !realShade(first) && !realShade(second) && !bothGround)
        warn.push('A new lead starts grey. You can change its colour after saving.')
      if (second === 'open') warn.push('This will replace the empty mark on ' + nicePin(other) + '.')
      if (old && previous !== other && visiblePad(previous) && !oldSlot(n, old))
        warn.push('Previous target · ' + nicePin(previous) + '.')
      if (!old && pinEnds[anchor]) warn.push('Completes the loose lead at ' + nicePin(anchor) + '.')
      if (old && a.n !== n) warn.push('Updates the existing lead ' + number(n) + '.')
      if (old && !done.has(n)) warn.push('The lead will remain unchecked.')
      if (!old && base.lines[pinByKey.get(other)]?.state === 'park')
        warn.push('This pad is reserved in the original plan.')
      if (!old && ignored.has('partDAC') && [src, dest].includes('a.22'))
        warn.push('The optional DAC stays ignored.')
      if (!old || previous !== other) {
        for (const k of [src, dest])
          if (isOpening(k))
            for (const t of actualIds()) {
              const item = get(t)
              if (
                t === n ||
                done.has(t) ||
                realCable(t, item) ||
                included(t) ||
                !ends(item).includes(k) ||
                staleSeat(t, item, k)
              )
                continue
              retire[t] = k
              warn.push('Releases the unused proposal for ' + number(t) + '. Its check stays unchanged.')
            }
        const busy = [src, dest].find((k) =>
          actualIds().some(
            (t) =>
              t !== n &&
              get(t) &&
              base.lines[t]?.state !== 'park' &&
              ends(get(t)).includes(k) &&
              !staleSeat(t, get(t), k) &&
              retire[t] !== k,
          ),
        )
        if (busy) return { error: nicePin(busy) + ' is already assigned. Move that lead first.' }
      }
      return { n, old, previous, patch: checkRow(p, n), retire, warn }
    }
    function previewTarget(k, fromInput) {
      if (!chooser) return
      chooser.next = k
      $('saveTarget').disabled = true
      const box = $('targetPreview'),
        msg = $('targetError'),
        cursor = $('pinCursor')
      box.textContent = ''
      msg.textContent = ''
      msg.dataset.level = ''
      cursor.replaceChildren()
      $('tracedLead').replaceChildren()
      if (!k || !visiblePad(k)) {
        if (fromInput && $('targetRef').value.trim())
          msg.textContent =
            'Enter A1–' + ($('targetBoard').value === 'White' ? 'W' : 'Q') + '10, for example F3.'
        return
      }
      if (!fromInput) showBoard(areaFor(k), k)
      const [x, y] = under(plotPins[k])
      for (const [r, c, w] of [
        [1.45, '#0e2934', 0.36],
        [1.45, '#ffb116', 0.24],
      ])
        elSVG(cursor, 'circle', { cx: x, cy: y, r, fill: 'none', stroke: c, 'stroke-width': w })
      const t = targetProposal(chooser.src, k)
      box.textContent = nicePin(chooser.src) + ' → ' + nicePin(k) + (bandLabel(k) ? ' · ' + bandLabel(k) : '')
      if (t.error) {
        msg.textContent = t.error
        msg.dataset.level = 'block'
        return
      }
      drawTrace(chooser.src, { peer: k })
      msg.textContent = t.warn.join('\n')
      $('saveTarget').disabled = false
    }
    function applyTarget() {
      if (!chooser || !chooser.next) return
      const { src, next, box, area } = chooser
      const t = targetProposal(src, next)
      if (t.error) return previewTarget(next, false)
      closeTarget()
      selectZone(area, true)
      setBox(box)
      tapSpot(src)
      saveRoute(src, next, t)
    }
    function saveRoute(src, next, t) {
      const { n, old, previous, patch, retire } = t
      track()
      detached = { ...detached, ...retire }
      delete detached[n]
      edits = { ...edits, [n]: patch }
      pinEnds = { ...pinEnds }
      padMarks = { ...padMarks }
      holeMarks = { ...holeMarks }
      for (const k of [src, next]) {
        delete pinEnds[k]
        delete padMarks[k]
        if (pins[k].address) delete holeMarks[pins[k].address]
      }
      if (!old) {
        done.add(n)
        nextId = n + 1
      }
      if (
        old &&
        previous &&
        !ends(patch).includes(previous) &&
        isPad(previous) &&
        pinColour(previous) !== 'open' &&
        realShade(pinColour(previous))
      )
        padMarks[previous] = pinColour(previous)
      refreshAssignment(true)
    }
    function refreshAssignment(force = false) {
      const keep = selected
      if (force || active) {
        mount(true)
        selected = keep
      }
      refresh()
      save()
    }
    function setupTargets() {
      $('targetBoard').onchange = () => {
        const area = $('targetBoard').value
        showBoard(area)
        selectZone(area, true)
        previewTarget('', false)
      }
      $('targetRef').oninput = () => {
        const text = $('targetRef').value.trim().toUpperCase()
        const m = text.match(/^(?:(WHITE|RED|BLUE|GREEN)\s*)?([A-W])(10|[1-9])$/)
        const name = m?.[1] ? titleCase(m[1].toLowerCase()) : $('targetBoard').value
        if (m && pinArea !== name) {
          $('targetBoard').value = name
          selectZone(name, true)
        }
        previewTarget(m ? addressKeys[name + ' ' + m[2] + m[3]] : '', true)
      }
      $('targetRef').onkeydown = (e) => {
        if (e.key === 'Enter' && !$('saveTarget').disabled) {
          e.preventDefault()
          applyTarget()
        }
      }
      $('targetPad').onchange = () => previewTarget($('targetPad').value, true)
      $('cancelTarget').onclick = $('dismissTarget').onclick = cancelTarget
      $('saveTarget').onclick = applyTarget
      document.addEventListener(
        'keydown',
        (e) => {
          if (chooser && e.key === 'Escape') {
            e.preventDefault()
            cancelTarget()
          }
        },
        true,
      )
    }

    // Each suggestion is symmetric. Hole guesses on a shared strip are interchangeable.
    const pairView = new Map(),
      traceNotes = new Map()
    let estimatesOn = true,
      previousFrame = null
    const guessAt = (k) => {
      const p = pairView.get(k)
      return p && (estimatesOn || p.saved) ? p : null
    }
    const stripKeys = (board, letter, start) =>
      Array.from({ length: 5 }, (_, i) => addressKeys[board + ' ' + letter + (start + i)])
    const isOpening = (k) => !!plotPins[k]?.address
    const sdIndex = { 'sd.3V3': 1, 'sd.CS': 2, 'sd.MOSI': 3, 'sd.CLK': 4, 'sd.MISO': 5, 'sd.GND': 6 }
    const traceName = (k) => (sdIndex[k] ? 'SD · ' + sdIndex[k] + ' from power' : nicePin(k))
    function rebuildTraces() {
      pairView.clear()
      traceNotes.clear()
      const free = (k) => !!k && visiblePad(k) && pinColour(k) !== 'open' && !pairView.has(k)
      const end = (n) => {
        const p = get(n)
        if (!p || !done.has(n) || !included(n)) return ''
        const k = ends(p).find(isPad)
        return k && wireInfo(k).n === n && !wireInfo(k).known ? k : ''
      }
      const shade = (k) => wireTintAtHole(k) || wireInfo(k).p?.sleeve || ''
      const available = (k) => free(k) && !seatIndex.has(k) && !wireInfo(k).known
      const same = (a, b) => a && b && tone(a).toLowerCase() === tone(b).toLowerCase()
      const pair = (a, b, kind, reason, opts = {}) => {
        if (!free(a) || !free(b) || a === b) return false
        if (!opts.saved && [a, b].some((k) => !available(k) && !wireInfo(k).partial)) return false
        const common = { kind, reason, saved: false, check: false, ...opts }
        for (const [src, peer] of [
          [a, b],
          [b, a],
        ])
          pairView.set(src, { ...common, peer })
        return true
      }
      const why = (k, note) => {
        if (k && visiblePad(k)) traceNotes.set(k, note)
      }
      for (const k of pinByKey.keys()) {
        const w = wireInfo(k)
        if (w.known && done.has(w.n) && wireInfo(w.peer).peer === k && wireInfo(w.peer).known)
          pair(
            k,
            w.peer,
            w.confirmed ? 'Confirmed endpoints' : 'Saved',
            w.confirmed
              ? 'Both endpoints are confirmed. The path between them is unspecified.'
              : realCable(w.n, w.p)
                ? 'These ends are recorded together.'
                : 'A checked direct lead in your map.',
            { saved: true, confirmed: !!w.confirmed },
          )
      }
      function bank(board, l, start, ids, extra = '') {
        const slots = stripKeys(board, l, start),
          first = slots[0],
          read = readingAt(first)
        const stock = read && !read.positions ? [...read.colours] : null
        const consume = (c) => {
          if (!stock) return true
          const i = stock.findIndex((x) => same(x, c))
          if (i < 0) return false
          stock.splice(i, 1)
          return true
        }
        for (const k of slots) if (realShade(pinColour(k))) consume(pinColour(k))
        const candidates = ids
          .map((n) => (n === 66 && wireInfo(addressKeys['Red E8']).partial ? addressKeys['Red E8'] : end(n)))
          .filter((k) => k && (available(k) || wireInfo(k).partial) && fitsSignal(first, signalOf(k)))
        for (const countOnly of [false, true]) {
          for (const k of candidates) {
            if (!free(k)) continue
            const c = shade(k)
            if (!realShade(c)) continue
            const choices = slots.filter(
              (h) => available(h) && (countOnly ? !pinColour(h) : same(pinColour(h), c)),
            )
            if (!choices.length || (countOnly && (!stock || !consume(c)))) continue
            const multiple = choices.length > 1 || candidates.filter((t) => same(shade(t), c)).length > 1
            const detail = countOnly
              ? 'The count fits this strip. This hole is a placeholder.'
              : multiple
                ? 'Several positions fit. One matching hole is shown.'
                : 'The signal and plug colour match.'
            pair(
              k,
              choices[0],
              k === 'pio.V'
                ? 'Direct 5 V feed'
                : countOnly
                  ? 'Strip count'
                  : multiple
                    ? 'Equivalent hole'
                    : 'Likely end',
              (k === 'pio.V'
                ? 'Direct to Blue +5 V. Exact hole interchangeable. Switch and protection absent from this path.'
                : detail) + (extra ? ' ' + extra : ''),
              { shade: c },
            )
          }
        }
      }
      const white = (l, start, ids, note) => bank('White', l, start, ids, note)
      white('A', 6, [29, 32, 30, 31])
      white('B', 6, [33, 36, 34, 35])
      white('I', 1, [114, 112, 113, 111])
      white(
        'J',
        1,
        [118, 115, 116, 117],
        'B has the brown lead. The three grey leads are interchangeable here.',
      )
      white('F', 6, [21, 134], 'D UART is a guess.')
      white('G', 6, [22, 135], 'D UART is a guess.')
      white('M', 1, [65, 84, 149], 'Check the two purple Mic 2 leads.')
      white('P', 1, [61, 73, 77, 85, 66])
      white('V', 1, [79, 80, 104, 63, 106])
      white('W', 1, [81, 82, 105, 64, 107])
      white('J', 6, [45, 46, 47, 48])
      white('K', 6, [49, 50, 51, 52])
      white('L', 6, [53, 54, 55, 56])
      white('N', 6, [37, 40, 38, 39])
      white('O', 6, [41, 44, 42, 43])
      bank(
        'Blue',
        'A',
        1,
        [120, 9, 97, 95, 121],
        'All five plugs are red. Verify the feed before applying power.',
      )
      for (const [l, f, ids] of [
        ['A', 1, [27, 129]],
        ['B', 1, [26, 128]],
        ['A', 6, [24, 136]],
        ['B', 6, [25, 137]],
      ])
        bank('Red', l, f, ids, 'C is inferred from the Red board assignment.')
      bank('Red', 'E', 6, [141, 103], 'Check the two purple Mic 2 leads.')
      for (const [key] of bandRects) {
        const b = bands[key]
        if (!b?.signal || b.signal === 'sigGround') continue
        const holes = strips[key] || []
        for (const h of holes) {
          if (!available(h) || !realShade(pinColour(h))) continue
          const k = groupMatches(h).find((t) => available(t) && isPad(t))
          if (k)
            pair(k, h, 'Strip match', 'This marked plug matches the colour and signal.', {
              shade: pinColour(h),
            })
        }
      }
      const reader = [end(145), end(143), end(142), end(71)].filter(Boolean)
      for (const n of [69, 70, 72, 144]) {
        const k = end(n)
        if (!available(k)) continue
        const dest = reader.find((t) => available(t) && same(shade(k), shade(t)))
        if (dest)
          pair(
            k,
            dest,
            'SD · colour only',
            'Count from the power end. Check the printed contact name before using this route. Colour alone cannot establish function.',
            { check: true },
          )
      }
      for (const [left, right] of [
        [13, 124],
        [14, 125],
        [18, 126],
        [19, 127],
        [11, 130],
        [12, 131],
        [16, 132],
        [17, 133],
        [75, 146],
        [76, 147],
        [83, 148],
      ]) {
        const k = end(left),
          t = end(right)
        if (!available(k) || !available(t) || signalOf(k) !== signalOf(t) || !same(shade(k), shade(t)))
          continue
        pair(
          k,
          t,
          'Likely endpoints',
          'A matching pair for this signal. The path between them may include a join.',
        )
      }
      const blue = ['A', 'B', 'C', 'D'].map((l) => stripKeys('Blue', l, 6))
      const whiteG = ['A', 'B', 'C', 'D', 'E'].flatMap((l) => stripKeys('White', l, 1))
      const net = new Map(),
        root = (s) => (net.has(s) ? root(net.get(s)) : s)
      function union(a, b) {
        const x = root(strip(a)),
          y = root(strip(b))
        if (x !== y) net.set(x, y)
      }
      let hasLink = false,
        local = 0
      for (const [k, v] of bridgeSeats) {
        if (k > v.peer) continue
        union(k, v.peer)
        if (zoneOf(k) !== zoneOf(v.peer)) hasLink = true
        else if (zoneOf(k) === 'Blue') local++
      }
      const emptySeat = (k) => available(k) && !pinColour(k) && isGround(k)
      const groundData = report.groundCount
      if (groundData) {
        for (let i = 0; i < blue.length - 1 && local < groundData.links; i++) {
          const a = blue[i].find(emptySeat),
            b = blue[i + 1].find(emptySeat)
          if (!a || !b || root(strip(a)) === root(strip(b))) continue
          if (
            pair(
              a,
              b,
              'Possible jumper',
              'Three short links were reported across Blue A–D. This is one possible arrangement. Confirming uses turquoise as the jumper marker.',
            )
          ) {
            union(a, b)
            local++
          }
        }
        const blueAll = blue.flat(),
          quota = { ...groundData.leads }
        const take = (c) => {
          if (!quota[c]) return false
          quota[c]--
          return true
        }
        for (const k of blueAll) {
          const far = bridgeSeats.get(k)?.peer
          if (!far || zoneOf(far) !== 'Blue') take(pinColour(k))
        }
        if (!hasLink) {
          const marked = blueAll.find((k) => available(k) && pinColour(k) === 'black')
          const a = marked || blueAll.find(emptySeat),
            b = whiteG.find((k) => available(k) && pinColour(k) === 'black')
          if (a && b && (marked || take('black')))
            pair(a, b, 'Ground link', 'Trace the link between the two ground groups.', { shade: 'black' })
        }
        const refs = [
          96,
          1,
          3,
          4,
          5,
          62,
          68,
          74,
          78,
          86,
          87,
          90,
          119,
          123,
          98,
          10,
          'c.G18',
          'b.G18',
          'b.G23',
          'c.G23',
        ]
        const pads = refs
          .map((x) => (typeof x === 'string' ? x : end(x)))
          .filter((k) => available(k) && signalOf(k) === 'sigGround' && realShade(shade(k)))
        const knownHoles = [...whiteG, ...blueAll]
        for (const k of pads) {
          const c = shade(k)
          const h = knownHoles.find((t) => available(t) && same(pinColour(t), c) && isGround(t))
          if (h)
            pair(
              k,
              h,
              'Possible return',
              'One of the recorded ground leads fits. Check which return uses this hole.',
              { shade: c },
            )
        }
        for (const k of pads) {
          if (!available(k)) continue
          const c = shade(k),
            h = blueAll.find(emptySeat)
          if (h && take(c))
            pair(
              k,
              h,
              k === 'rgb.G' ? 'Confirmed group' : 'Possible return',
              k === 'rgb.G'
                ? 'Black changes to brown. Blue ground confirmed. The hole is illustrative.'
                : 'Blue ground was counted by colour. This is one possible assignment.',
              { shade: c },
            )
          if (!pairView.has(k))
            why(
              k,
              'Ground lead. The counted ends of this colour are already allocated. Check for an extension or a direct connection.',
            )
        }
      }
      for (const l of ['V', 'W'])
        for (const k of stripKeys('White', l, 1))
          if (available(k) && realShade(pinColour(k)) && readingAt(k))
            why(
              k,
              'Five plugs were reported. A, the amp and both microphones account for four. The fifth could be the optional DAC. Its target is unknown.',
            )
      for (const k of ['mic2.VDD', 'mic2.SD'])
        if (!wireInfo(k).known)
          why(k, 'Both Mic 2 leads are purple in the map. Separate the supply on Red E from data on White M.')
      for (const k of [end(15), end(20), end(28)])
        if (free(k))
          why(k, 'No individual debug ground reading. The ground count does not identify this lead.')
    }
    // One path for each visible pair. Keep the selected trace on its own layer.
    let showTraces = false
    function drawOverview(selected) {
      const paths = $('allTraces')
      paths.replaceChildren()
      $('showTraces').setAttribute('aria-pressed', String(showTraces))
      if (!showTraces || chooser) return
      const onTop = pinArea === 'Green'
      for (const [a, match] of pairView) {
        const b = match.peer
        if (a >= b || !guessAt(a) || a === selected || b === selected) continue
        if ([a, b].some((k) => !visiblePad(k) || (areaFor(k) === 'Green') !== onTop)) continue
        const [x, y] = under(plotPins[a]),
          [u, z] = under(plotPins[b])
        const ink = tone(match.shade || pinColour(a) || pinColour(b) || 'grey')
        const shape = {
          d: 'M ' + x + ' ' + y + ' L ' + u + ' ' + z,
          'vector-effect': 'non-scaling-stroke',
          'stroke-linecap': 'round',
          fill: 'none',
        }
        if (!match.saved) shape['stroke-dasharray'] = '4 4'
        const layer = elSVG(paths, 'g', {
          'data-kind': match.saved ? 'saved' : 'guess',
          opacity: selected ? 0.3 : 0.71,
        })
        elSVG(layer, 'path', {
          ...shape,
          stroke: ink === '#ffffff' ? '#41515b' : 'white',
          'stroke-width': 3.3,
        })
        elSVG(layer, 'path', { ...shape, stroke: ink, 'stroke-width': 1.75 })
      }
    }
    function drawTrace(k, v) {
      drawOverview(k)
      const g = $('tracedLead')
      g.replaceChildren()
      if (!k || !v || !visiblePad(v.peer) || !visiblePad(k)) return
      if ([k, v.peer].some((x) => (pinArea === 'Green') !== (areaFor(x) === 'Green'))) return
      const [x, y] = under(plotPins[k]),
        [u, z] = under(plotPins[v.peer])
      const dx = u - x,
        dy = z - y,
        d = Math.hypot(dx, dy)
      if (!d) return
      const trim = Math.min(1.34, d * 0.25)
      const a = x + (dx * trim) / d,
        b = y + (dy * trim) / d,
        c = u - (dx * trim) / d,
        e = z - (dy * trim) / d
      const colour = v.check ? '#b45309' : v.saved ? '#036255' : '#165584'
      const common = {
        'pointer-events': 'none',
        'stroke-linecap': 'round',
        'vector-effect': 'non-scaling-stroke',
        fill: 'none',
      }
      const shape = { ...common, d: 'M ' + a + ' ' + b + ' L ' + c + ' ' + e }
      if (!v.saved) shape['stroke-dasharray'] = '5 4'
      elSVG(g, 'path', { ...shape, stroke: '#fff', 'stroke-width': 4.4, opacity: 0.58 })
      elSVG(g, 'path', { ...shape, stroke: colour, 'stroke-width': 2.1, opacity: 0.74 })
      for (const [w, s] of [
        [4.5, 'white'],
        [2.15, colour],
      ])
        elSVG(g, 'circle', { ...common, cx: u, cy: z, r: 1.41, stroke: s, 'stroke-width': w, opacity: 0.96 })
    }
    function fitTrace() {
      const v = guessAt(tapped)
      if (!v) return
      if (previousFrame) {
        const f = previousFrame
        previousFrame = null
        selectZone(f.area, true)
        setBox(f.box)
      } else {
        const f = { area: pinArea, box: view.slice() }
        selectZone(areaFor(tapped) === 'Green' ? 'Green' : 'Panel', true)
        setBox(boundsFor([plotPins[tapped].xy, plotPins[v.peer].xy], 6))
        previousFrame = f
      }
      showTrace(tapped)
      save()
    }
    function showTrace(k) {
      const v = guessAt(k),
        label = $('traceLabel'),
        fit = $('showPair'),
        bar = $('traceBar'),
        why = $('traceWhy'),
        action = $('traceReview')
      drawTrace(k, v)
      updateConfirmButtons(k, v)
      const note = traceNotes.get(k) || ''
      action.hidden = true
      fit.hidden = !v
      fit.textContent = previousFrame ? 'Back to view' : 'Show both'
      bar.dataset.kind = !k ? 'none' : v?.check ? 'check' : v?.saved ? 'saved' : 'guess'
      const total = [...pairView.values()].filter((o) => !o.saved).length / 2
      $('guessSwitch').setAttribute('aria-pressed', String(estimatesOn))
      $('guessSwitch').textContent = estimatesOn ? 'Guesses on' : 'Guesses off'
      label.textContent = v
        ? traceName(k) +
          '  ↔  ' +
          traceName(v.peer) +
          (v.saved ? '  ·  saved' : v.check ? '  ·  check' : '  ·  guess')
        : k
          ? traceName(k) + (pinColour(k) === 'open' ? '  ·  empty' : '  ·  end unknown')
          : 'Tap an end to confirm  ·  solid = saved, dashed = guess' +
            (estimatesOn ? ' (' + total + ')' : '')
      traceReviewList()
      if (!k) return
      const message = [v?.reason, estimatesOn && note].filter(Boolean).join(' ')
      why.hidden = !message
      why.textContent = message
      $('targetBox').dataset.trace = bar.dataset.kind
      if (!v) {
        if (!wireInfo(k).known && wireInfo(k).peer && !wireInfo(k).partial) {
          $('targetName').textContent = bandLabel(k) || signalText(signalOf(k)) || 'Untraced end'
          $('targetJump').hidden = true
          $('targetTag').textContent = 'No saved end'
        }
        if (pinColour(k) === 'open') {
          $('targetName').textContent = 'Empty contact'
          $('targetJump').hidden = true
        }
        return
      }
      const peer = v.peer,
        tag = $('targetTag'),
        jump = $('targetJump')
      if (v.confirmed) {
        tag.textContent = 'Confirmed endpoints'
        $('targetName').textContent = traceName(peer)
        jump.textContent = 'Go to other end'
        jump.hidden = false
        jump.onclick = () => goEnd(peer)
      }
      if (!v.saved) {
        tag.replaceChildren()
        const c = pinColour(peer) || v.shade
        if (realShade(c)) addDot(tag, c)
        const name = document.createElement('span')
        name.textContent = 'Guess · ' + v.kind
        tag.append(name)
        $('targetName').textContent = traceName(peer)
        jump.textContent = 'Go to guess'
        jump.hidden = false
        jump.onclick = () => goEnd(peer)
        if (!v.check && (isOpening(k) || isOpening(peer)) && !targetProposal(k, peer).error) {
          action.hidden = false
          action.onclick = () => startTarget(k, peer)
        }
      }
    }
    function toggleEstimates() {
      estimatesOn = !estimatesOn
      for (const k of spots.keys()) if (isOpening(k)) updateSpot(k)
      if (!estimatesOn && previousFrame) {
        const f = previousFrame
        previousFrame = null
        selectZone(f.area, true)
        setBox(f.box)
      }
      tapSpot(tapped)
    }
    function traceRows() {
      const rows = [
        [
          'Status',
          'Basis',
          'End A',
          'Reading A',
          'End B',
          'Reading B',
          'Assumed colour at unmarked hole',
          'Notes',
        ],
      ]
      const seen = new Set()
      for (const [k, v] of pairView) {
        if (seen.has(k)) continue
        seen.add(k)
        seen.add(v.peer)
        const other = v.peer,
          assumed = [k, other].some((x) => isOpening(x) && !pinColour(x)) ? v.shade || '' : ''
        rows.push([
          v.saved ? 'Saved' : v.check ? 'Review guess' : 'Guess',
          v.kind,
          traceName(k),
          pinColour(k),
          traceName(other),
          pinColour(other),
          assumed,
          v.reason,
        ])
      }
      for (const [k, note] of traceNotes)
        if (!seen.has(k) && realShade(pinColour(k)))
          rows.push(['Unpaired', '', traceName(k), pinColour(k), '', '', '', note])
      return rows
    }
    function exportTrace() {
      const quote = (s) => {
        const t = String(s)
        return '"' + (/^\s*[=+@-]/.test(t) ? "'" : '') + t.replaceAll('"', '""') + '"'
      }
      download(
        '\uFEFF' +
          traceRows()
            .map((r) => r.map(quote).join(','))
            .join('\r\n'),
        'text/csv;charset=utf-8',
        'miniMIDI-trace-review.csv',
      )
    }
    function traceReviewList() {
      const slot = $('reviewPairs'),
        body = $('reviewLinks')
      body.replaceChildren()
      slot.hidden = !!tapped || !estimatesOn
      if (slot.hidden) return
      const single = [...traceNotes.keys()].filter((k) => !pairView.has(k) && realShade(pinColour(k)))
      const flags = [...pairView.keys()].filter((k) => pairView.get(k).check && isPad(k) && !sdIndex[k])
      const count = [...pairView.values()].filter((x) => x.saved).length / 2
      $('reviewTotals').textContent = count + ' saved pairs · ' + (pairView.size / 2 - count) + ' guesses'
      noteLine(
        body,
        'Tap either end and choose Confirm guess. To change the hole first, choose Set target. Use Undo to undo a confirmation.',
      )
      if (flags.length) {
        noteLine(body, 'Check the colours or the pin labels')
        for (const k of flags)
          numberedButton(body, traceName(k) + ' ↔ ' + traceName(pairView.get(k).peer), pinColour(k), () =>
            visitTrace(k),
          )
      }
      if (single.length) {
        const grounds = single.filter((t) => signalOf(t) === 'sigGround'),
          h = single.filter((t) => isOpening(t))
        if (grounds.length) {
          const colours = {}
          for (const t of grounds) {
            const c = wireTintAtHole(t) || pinColour(t)
            colours[c] = (colours[c] || 0) + 1
          }
          noteLine(
            body,
            'Ground ends still unmatched by count · ' +
              Object.entries(colours)
                .map(([c, n]) => n + ' ' + c)
                .join(', ') +
              '. The pins below depend on the guesses. Check for joins or colour changes.',
          )
        }
        if (h.length)
          noteLine(
            body,
            'One extra plug on each I²S clock strip. The DAC could explain them. The exact holes are guesses.',
          )
        for (const k of single) numberedButton(body, traceName(k), pinColour(k), () => goEnd(k))
      }
      newButton(body, 'Save pairings CSV', exportTrace)
    }
    function visitTrace(k) {
      if (!guessAt(k)) return goEnd(k)
      selectZone(areaFor(k), true)
      tapSpot(k)
      fitTrace()
      $('layout').scrollIntoView({ block: 'nearest' })
    }

    let confirmedEnds = []
    function readEndPairs(value) {
      if (value === undefined) return []
      const seen = new Set()
      assert(
        Array.isArray(value) && value.length <= pinKeys.length / 2,
        'Invalid list of confirmed endpoints.',
      )
      return value.map((pair) => {
        assert(Array.isArray(pair) && pair.length === 2, 'Invalid endpoint pair.')
        for (const k of pair) {
          assert(
            typeof k === 'string' && allowed(pins, k) && isPad(k) && !seen.has(k),
            'An endpoint is missing or paired twice.',
          )
          seen.add(k)
        }
        return pair.slice()
      })
    }
    function confirmedPeer(k) {
      if (!k || !confirmedEnds.length || !isPad(k)) return ''
      const row = confirmedEnds.find((t) => t.includes(k))
      return row ? (row[0] === k ? row[1] : row[0]) : ''
    }
    function syncEndPairs() {
      if (!confirmedEnds.length) return
      confirmedEnds = confirmedEnds.filter((pair) =>
        pair.every((k) => {
          const n = pinByKey.get(k),
            p = n && get(n)
          return p && done.has(n) && !realCable(n, p) && ends(p).some(isOpening) && padMarks[k] !== 'open'
        }),
      )
    }
    function removeEndPair() {
      if (!tapped || !confirmedPeer(tapped)) return
      track()
      confirmedEnds = confirmedEnds.filter((pair) => !pair.includes(tapped))
      refreshAssignment(true)
    }
    function confirmGuess() {
      const k = tapped,
        v = guessAt(k)
      if (!v || v.saved || chooser || !pinView) return
      const peer = v.peer
      if (!visiblePad(k) || !visiblePad(peer) || guessAt(peer)?.peer !== k) return
      if (isPad(k) && isPad(peer)) {
        if (
          [k, peer].some(
            (x) => confirmedPeer(x) || wireInfo(x).known || !wireInfo(x).p || !done.has(wireInfo(x).n),
          )
        )
          return
        track()
        confirmedEnds = [...confirmedEnds, [k, peer]]
        refreshAssignment(true)
      } else {
        const t = targetProposal(k, peer)
        if (t.error) {
          $('traceWhy').hidden = false
          $('traceWhy').textContent = t.error
          return
        }
        saveRoute(k, peer, t)
      }
      if (guessAt(k)?.saved && guessAt(k).peer === peer) {
        $('traceLabel').textContent = traceName(k) + '  ↔  ' + traceName(peer) + '  ·  confirmed'
        $('traceWhy').hidden = false
        $('traceWhy').textContent =
          (confirmedPeer(k)
            ? 'Endpoints confirmed. Both lead records are preserved.'
            : 'Connection confirmed.') + ' Use Undo to restore the guess.'
      }
    }
    function updateConfirmButtons(k, v) {
      const shown = !!v && !v.saved
      for (const id of ['confirmGuess', 'confirmTarget']) {
        const button = $(id)
        button.hidden = !shown
        button.disabled = !shown
        button.title = shown ? 'Confirm ' + traceName(k) + ' ↔ ' + traceName(v.peer) : ''
      }
      $('clearPair').hidden = !v?.confirmed
      if (!shown) return
      const tip = v.check
        ? 'Records the two physical ends. Verify the contact functions separately.'
        : v.kind === 'Possible jumper'
          ? 'Confirm these two jumper holes. You can change the default jumper colour.'
          : isPad(k) && isPad(v.peer)
            ? 'Save these endpoints together. Both lead IDs are kept.'
            : 'Save this pin and hole assignment.'
      $('confirmGuess').title += ' · ' + tip
      $('confirmTarget').title = $('confirmGuess').title
    }

    const handSteps = [
      {
        id: 'returns',
        name: 'Trace D and the two ground groups',
        key: 'Blue A8',
        points: [
          ['D GND', 'd.GND'],
          ['Blue A8', 'Blue A8'],
          ['Blue A7', 'Blue A7'],
          ['White E5', 'White E5'],
          ['A10 ↔ D10', 'Blue A10'],
          ['D6 ↔ B6', 'Blue D6'],
          ['A6 ↔ C6', 'Blue A6'],
        ],
        lines: [
          'Follow the brown lead from D GND to Blue A8. The black link from Blue A7 to White E5 joins the two ground groups. Blue A1–5 is a separate 5 V strip.',
          'On Blue, the three short links A6–C6, A10–D10 and D6–B6 join C, A, D and B. On White, E3–C2, C1–A1, A5–D5 and D2–B1 join E, C, A, D and B. Turquoise is a jumper marker.',
          'This step covers D and the links. The totals still leave two black and one brown component ends to explain if each has its own lead to a strip. A join or colour change could account for them.',
        ],
      },
      {
        id: 'five',
        name: 'Separate the two supplies',
        key: 'Blue',
        points: [
          ['Strip +5 V', 'Blue A1'],
          ['Strip GND', 'rgb.G'],
          ['Inlet V', 'in.V'],
          ['Hub V', 'pio.V'],
          ['D 5V', 'd.5V'],
        ],
        lines: [
          'LED blue → red lands at Blue A1. LED black → brown reaches the Blue ground group. Any hole on the same connected strip is equivalent.',
          'Blue A1–5 goes directly to the right-side PIO socket for the black hub. This socket is live whenever the external supply is on. The switch shown in the reference plan is absent. Leave the branch off until protected.',
          'Keep external 5 V separate from A VBUS and 3.3 V. D uses external 5 V with its own USB disconnected.',
        ],
      },
      {
        id: 'logic',
        name: 'Separate 3.3 V from 5 V',
        key: 'White P1',
        points: [
          ['A 3V3', 'a.3V3'],
          ['White P', 'White P1'],
          ['Red E8', 'Red E8'],
          ['OLED VCC', 'oled.VCC'],
          ['SD power', 'sd.3V3'],
          ['Mic 1 VDD', 'mic.VDD'],
        ],
        lines: [
          'Start at A’s red 3V3 lead on H2.6. Follow it to White P1–5. The other four red leads should reach SD power, OLED VCC, Mic 1 VDD and Red E8.',
          'Red E8 extends the same 3.3 V group to E9 and E10. Check that no red wire links White P or Red E to the 5 V group on Blue. Look for an off-by-one plug at each end.',
        ],
      },
      {
        id: 'mics',
        name: 'Distinguish Mic 2’s purple leads',
        key: 'Red E9',
        points: [
          ['Red E9', 'Red E9'],
          ['Mic 2 VDD', 'mic2.VDD'],
          ['Mic 2 SD', 'mic2.SD'],
          ['Mic 2 L/R', 'mic2.L/R'],
          ['White M', 'White M1'],
          ['A GP21', 'a.21'],
        ],
        lines: [
          'Read the pin labels on Mic 2. Follow the purple VDD lead to Red E9, then follow the purple SD lead to White M1–5. The data strip should also contain Mic 1 SD (yellow) and A GP21 (purple). White M6–10 stays empty.',
          'Check Mic 2 L/R (blue) goes to Red E10 on 3.3 V. Mic 1 L/R (black) goes to ground. The two mics use opposite channel settings. Follow the GND contact on each mic separately.',
        ],
      },
      {
        id: 'reader',
        name: 'Read the SD labels',
        key: 'SD',
        points: [
          ['SD reader', 'SD'],
          ['A GP10', 'a.10'],
          ['A GP11', 'a.11'],
          ['A GP12', 'a.12'],
          ['A GP13', 'a.13'],
          ['A', 'A'],
        ],
        lines: [
          'Begin at the printed CLK and MISO labels on this reader. Follow CLK to A GP10 and MISO to A GP12. Check MOSI to GP11 and CS to GP13.',
          'The recorded colours from power are red, grey, purple, blue, green, black. The numbered dots count from power. The blue and green routes are colour guesses. If the labels are hidden, flag this step. Leave the leads in place.',
        ],
      },
      {
        id: 'audio',
        name: 'Find the fifth clock leads',
        key: 'White V1',
        points: [
          ['White V', 'White V1'],
          ['White W', 'White W1'],
          ['Amp DIN', 'amp.DIN'],
          ['A GP18', 'a.18'],
          ['A GP19', 'a.19'],
          ['Speaker', 'Speaker'],
        ],
        lines: [
          'White V1–5 (orange) should join A GP18 to both mic SCK pins and amp BCLK. White W1–5 (yellow) should join A GP19 to both mic WS pins and amp LRC.',
          'That accounts for four plugs per strip. Follow the fifth orange and fifth yellow to their ends. The optional DAC is one possibility. Flag any loose, exposed or unidentified end, including a lead to an unpowered module.',
          'A GP20 goes to amp DIN. Both speaker leads go to the amplifier output terminals. Neither speaker lead goes to the ground group.',
        ],
      },
      {
        id: 'bus',
        name: 'Check the shared strips',
        key: 'White',
        points: [
          ['White', 'White'],
          ['I²C SDA', 'White A6'],
          ['I²C SCL', 'White B6'],
          ['GP26', 'White I1'],
          ['GP28', 'White J2'],
          ['TDM D0', 'White J6'],
        ],
        lines: [
          'For A, B, C and D, compare each group on the lower half of White (6–10). A and B here mean the strip letters. A is GP2, B is GP3. J, K and L carry GP4, GP5 and GP6. N and O carry GP8 and GP9.',
          'The upper half (1–5) has I for GP26 and J for GP28. The brown B GP28 belongs with three grey leads on upper J. Lower J is the purple data strip. Keep the centre gap clear.',
        ],
      },
      {
        id: 'probe',
        name: 'Check probe and USB destinations',
        key: 'Probe',
        points: [
          ['Probe', 'Probe'],
          ['D RX', 'd.1'],
          ['D TX', 'd.0'],
          ['PIO D+', 'pio.D+'],
          ['PIO D−', 'pio.D−'],
          ['LED data', 'a.14'],
        ],
        lines: [
          'Check the ground returns of A, B, C and the probe. Check the proposed probe destinations. P1 reaches B, P2 reaches A and P4 reaches C. Orange goes to SWCLK and yellow to SWDIO. The probe’s 3V3 must stay separate from the target supplies.',
          'P3 reaches D by UART only. Probe GP9 to D GP1 is blue. Probe GP10 to D GP0 is green. The UART pairs cross TX to RX. Check that no debug plug has slipped one position.',
          'A GP16 to PIO D+ is green and GP17 to D− is blue. LED data is A GP14. Identify B’s hub cable and C’s computer cable. Leave every supply unplugged.',
        ],
      },
    ]
    let handReview = {},
      handPage = 0,
      handOpen = false
    const handStates = ['Traced', 'Unsure']
    function readHandReview(d) {
      const out = {}
      for (const s of handSteps) if (handStates.includes(d?.[s.id])) out[s.id] = d[s.id]
      return out
    }
    function handLocate(k) {
      if (chooser) cancelTarget()
      if (!pinView) switchPins(true, false)
      if (allowed(areas, k)) return selectZone(k)
      const key = addressKeys[k] || k
      if (!visiblePad(key)) return
      selectZone(areaFor(key), true)
      tapSpot(key)
      save()
    }
    function paintHand() {
      const marks = handSteps.map((s) => handReview[s.id]),
        yes = marks.filter((t) => t === 'Traced').length,
        open = marks.filter((t) => t === 'Unsure').length
      $('handToggle').setAttribute('aria-expanded', String(handOpen))
      $('handToggle').setAttribute('aria-pressed', String(handOpen))
      $('handToggle').textContent =
        (handOpen ? 'Close checks' : 'Before power') + ' · ' + yes + '/' + handSteps.length
      $('handBox').hidden = !handOpen
      if (!handOpen) return
      const s = handSteps[handPage],
        nav = $('handProgress'),
        content = $('handContent'),
        spots = $('handSpots')
      nav.replaceChildren()
      content.replaceChildren()
      spots.replaceChildren()
      $('handCount').textContent =
        yes + ' traced · ' + open + ' unsure · ' + (handSteps.length - yes - open) + ' unchecked'
      for (let i = 0; i <= handSteps.length; i++) {
        const t = handSteps[i],
          status = t && handReview[t.id]
        const b = newButton(
          nav,
          t ? (status === 'Traced' ? '✓ ' : status ? '? ' : '') + (i + 1) : 'Summary',
          () => gotoHand(i),
        )
        b.setAttribute('aria-current', i === handPage ? 'step' : 'false')
        b.dataset.verdict = status || ''
        b.title = t ? t.name : 'Review handoff'
        b.setAttribute(
          'aria-label',
          (t ? 'Step ' + (i + 1) + ' · ' + t.name : 'Summary') + (status ? ' · ' + status : ''),
        )
      }
      $('handTitle').textContent = s ? s.name : 'Ready to report back'
      $('handActions').hidden = !s
      if (!s) {
        const untraced = handSteps.filter((t) => handReview[t.id] !== 'Traced')
        noteLine(
          content,
          untraced.length
            ? 'Revisit these checks or report them as uncertain. Keep the bench unpowered.'
            : 'All groups marked traced by hand. Keep the bench unpowered for handoff. This records a visual check only.',
        )
        for (const t of untraced)
          newButton(spots, (handReview[t.id] || 'Unchecked') + ' · ' + t.name, () =>
            gotoHand(handSteps.indexOf(t)),
          )
        noteLine(
          content,
          'Save a local backup. Verify polarity, continuity and supply protection separately. No electrical tests have run.',
        )
        newButton(spots, 'Save backup', exportBench)
        return
      }
      for (const p of s.lines) noteLine(content, p)
      for (const [text, k] of s.points) {
        const b = newButton(spots, text, () => handLocate(k))
        const key = addressKeys[k] || k
        b.disabled = !allowed(areas, k) && !visiblePad(key)
        b.title = b.disabled ? 'Hidden in your component filter' : 'Locate ' + text + ' on the map'
      }
      $('handPrev').disabled = handPage === 0
      $('handNext').textContent = handPage === handSteps.length - 1 ? 'Summary →' : 'Next →'
      for (const id of ['handTraced', 'handUnsure'])
        $(id).setAttribute('aria-pressed', String(handReview[s.id] === $(id).dataset.mark))
    }
    function gotoHand(i) {
      handPage = Math.max(0, Math.min(handSteps.length, i))
      paintHand()
      if (handSteps[handPage]) handLocate(handSteps[handPage].key)
    }
    function setHandMark(val) {
      const t = handSteps[handPage]
      if (!t || !handStates.includes(val)) return
      track()
      handReview = { ...handReview }
      if (handReview[t.id] === val) delete handReview[t.id]
      else handReview[t.id] = val
      paintHand()
      save()
    }
    function bindHand() {
      $('handToggle').onclick = () => {
        handOpen = !handOpen
        if (handOpen) {
          if (chooser) cancelTarget()
          if (!pinView) switchPins(true, false)
          const i = handSteps.findIndex((s) => !handReview[s.id])
          gotoHand(i === -1 ? handSteps.length : i)
        } else paintHand()
      }
      $('handPrev').onclick = () => gotoHand(handPage - 1)
      $('handNext').onclick = () => gotoHand(handPage + 1)
      $('handTraced').dataset.mark = 'Traced'
      $('handUnsure').dataset.mark = 'Unsure'
      for (const id of ['handTraced', 'handUnsure']) $(id).onclick = () => setHandMark($(id).dataset.mark)
      paintHand()
    }

    function newButton(parent, text, fn) {
      const button = document.createElement('button')
      button.type = 'button'
      button.textContent = text
      button.onclick = fn
      parent.append(button)
      return button
    }
    function pinColour(k) {
      if (plotPins[k]?.address) return seatIndex.get(k)?.shade || holeMarks[plotPins[k].address] || ''
      if (padMarks[k]) return padMarks[k]
      if (pinEnds[k]) return pinEnds[k]
      if (tentative(k)) return boardA[k].status === 'unread' ? '' : boardA[k].colour
      if (stripsLed[k] && pinByKey.has(k)) return get(pinByKey.get(k)).sleeve
      if (boardA[k]?.colour === 'open' && (!pinByKey.has(k) || !done.has(pinByKey.get(k)))) return 'open'
      const n = pinByKey.get(k)
      if (!n) return knownKeys.has(k) ? 'open' : ''
      return done.has(n) && (knownKeys.has(k) || changed(n)) ? get(n).sleeve : ''
    }
    function under(p) {
      return p.xy.map((v) => Math.round((210 - v) * 100) / 100)
    }
    function vectorText(parent, x, y, text, fg, size, wide = false) {
      const w = wide ? size * Math.max(1.7, text.length * 0.82) : 2.32,
        h = wide ? size * 1.6 : 2.32
      const tag = elSVG(parent, 'image', {
        x: x - w / 2,
        y: y - h / 2,
        width: w,
        height: h,
        'pointer-events': 'none',
      })
      tag.setAttribute(
        'href',
        'data:image/svg+xml;charset=utf-8,' +
          encodeURIComponent(
            '<svg xmlns="http://www.w3.org/2000/svg" width="' +
              Math.ceil(w * 28) +
              '" height="' +
              Math.ceil(h * 28) +
              '" viewBox="0 0 ' +
              w +
              ' ' +
              h +
              '"><text x="' +
              w / 2 +
              '" y="' +
              (h / 2 + size * 0.35) +
              '" text-anchor="middle" fill="' +
              fg +
              '" font-family="Arial, sans-serif" font-weight="700" font-size="' +
              size +
              '">' +
              htm(text) +
              '</text></svg>',
          ),
      )
      return tag
    }
    function buildSurface() {
      let target = $('surfaceSpots')
      const labelAt = (x, y, text, fg, size = 1.6) => vectorText(target, x, y, String(text), fg, size, true)
      const boxAt = (x, y, width, height, rx, fill, stroke = 'none') =>
        elSVG(target, 'rect', { x, y, width, height, rx, fill, stroke, 'stroke-width': 0.22 })
      for (const [name, x, y, w, h, body, ink, edge] of [
        ['White', 62.7, 84.6, 90.6, 52.9, '#fdfdfa', '#274552', '#8ba3ab'],
        ['Red', 75.4, 142.5, 47.3, 35.6, '#a32a41', '#fff', '#712236'],
        ['Blue', 127.6, 142.6, 35.4, 47.3, '#334d9e', '#fff', '#26356e'],
        ['Green', 127.6, 142.6, 35.4, 47.3, '#187057', '#fff', '#064332'],
      ]) {
        const greenTop = name === 'Green'
        target = greenTop ? $('topSpots') : $('surfaceSpots')
        const vertical = name === 'Blue' || greenTop,
          wide = name === 'White',
          last = wide ? 'W' : 'Q'
        boxAt(x, y, w, h, 1.3, body, edge)
        const cx = x + w / 2,
          cy = y + h / 2
        if (wide) {
          for (let i = 0; i < 20; i++)
            for (const yy of [88.68, 129.32])
              boxAt(108 + (i + Math.floor(i / 5) - 11) * 2.54 - 0.57, yy - 0.57, 1.14, 1.14, 0.18, '#d7e1e2')
          labelAt(cx, 133.7, 'OUTER RAILS  ·  SEPARATE', edge, 1.47)
        }
        if (vertical) {
          boxAt(144, 144.1, 3.8, 44, 1, edge)
          const t = labelAt(
            145.9,
            166,
            greenTop ? 'GREEN    /    TOP    ·    JACK ↑' : 'BLUE   /   A – Q',
            ink,
            1.73,
          )
          t.setAttribute('transform', 'rotate(-90 145.9 166)')
        } else {
          const mid = wide ? 109 : 159.8
          boxAt(cx - (wide ? 31 : 21), mid - 1.85, wide ? 62 : 42, 3.7, 1, wide ? '#dceae9' : edge)
          labelAt(cx, mid, name.toUpperCase() + '   /   A – ' + last, ink, 1.77)
        }
        for (const [addr, k] of Object.entries(addressKeys)) {
          if (!addr.startsWith(name + ' ')) continue
          const id = addr.split(' ')[1],
            ch = id[0],
            n = Number(id.slice(1)),
            [px, py] = under(plotPins[k])
          if (n === 1 || n === 6) {
            const shade = wide ? '#dae7ea' : name === 'Red' ? '#d47783' : greenTop ? '#81cdad' : '#8299e4'
            if (!stripBackdrop(target, k, px, py, vertical)) {
              const rect = boxAt(
                px - 1.12,
                py - 1.12,
                vertical ? 12.4 : 2.24,
                vertical ? 2.24 : 12.4,
                0.55,
                shade,
              )
              rememberBand(k, rect, shade, 'none')
            }
          }
          if (n === 1 || n === 10) {
            const off = n === 1 ? -2.25 : wide ? 2.45 : 2.55
            if (vertical) labelAt(px + off, py, ch, ink, 1.54)
            else labelAt(px, py + off, ch, ink, 1.58)
          }
          if (ch === 'A' || ch === last) {
            const off = ch === 'A' ? -2.3 : 2.18
            if (vertical) {
              if (ch === 'A' || name !== 'Blue') labelAt(px, py + off, n, ink, 1.5)
            } else labelAt(px + off, py, n, ink, 1.5)
          }
        }
      }
      powerOverlay()
      for (const [k, p] of Object.entries(plotPins)) {
        if (['partDAC', 'partRole', 'partSupply'].includes(p.part)) continue
        target = p.part === 'partGreen' ? $('topSpots') : $('surfaceSpots')
        const [x, y] = under(p),
          hole = !!p.address
        const area = elSVG(target, 'g', { 'data-touch': k, transform: 'translate(' + x + ' ' + y + ')' })
        const info = elSVG(area, 'title', {})
        elSVG(area, 'rect', {
          x: -1.25,
          y: -1.25,
          width: 2.5,
          height: 2.5,
          fill: 'transparent',
          'pointer-events': 'all',
        })
        const face = elSVG(area, 'circle', { r: hole ? 0.75 : 1.13, 'stroke-width': 0.15 })
        const text = elSVG(area, 'g', { 'pointer-events': 'none' })
        spots.set(k, { area, face, text, info })
      }
    }
    function updateSpot(k) {
      const entry = spots.get(k)
      if (!entry) return
      const { face, text, area, info } = entry,
        p = plotPins[k],
        hole = !!p.address,
        val = pinColour(k)
      const hidden = ignored.has(p.part) && p.part !== 'partGreen'
      area.style.display = hidden ? 'none' : ''
      const empty = val === 'open',
        clr = val && !empty ? tone(val) : ''
      const bg = clr || (empty ? (hole ? '#e7edf1' : '#c3d1db') : hole ? '#f7fafb' : '#334653')
      const whiteInk = clr ? !['grey', 'yellow', 'white', 'turquoise', 'orange'].includes(val) : !empty
      face.setAttribute('fill', bg)
      face.setAttribute('stroke', empty || val === 'white' ? '#304558' : hole && !val ? '#53657b' : '#f9fafb')
      face.setAttribute('stroke-width', val === 'white' ? 0.25 : clr ? 0.16 : 0.11)
      face.setAttribute('stroke-dasharray', val ? 'none' : '.46 .29')
      face.setAttribute('r', hole ? (clr ? 1.06 : empty ? 0.76 : 0.6) : 1.13)
      let ink = whiteInk ? '#fff' : '#102432'
      info.textContent =
        (p.address || displayName(k)) +
        ' · ' +
        (val || 'Unreported') +
        (pinEnds[k] ? ' · Far end unknown' : '')
      if (hole && bandLabel(k)) info.textContent += ' · ' + bandLabel(k)
      const pick = guessAt(k)
      if (pick) {
        info.textContent += ' · ' + (pick.saved ? 'Saved' : 'Guess') + ' ↔ ' + traceName(pick.peer)
        if (hole && !val && !pick.saved) {
          face.setAttribute('r', 0.88)
          face.setAttribute('stroke-dasharray', '.44 .27')
          face.setAttribute('stroke', pick.check ? '#93370a' : '#173e57')
          face.setAttribute('stroke-width', 0.2)
          face.setAttribute('fill', realShade(pick.shade) ? tone(pick.shade) : '#b7d7e5')
          face.setAttribute('fill-opacity', 0.5)
        }
      }
      if (!pick || pick.saved || val) face.setAttribute('fill-opacity', 1)
      const link = bridgeSeats.get(k)
      if (link) info.textContent += ' · ' + number(link.n) + ' ↔ ' + pins[link.peer].address
      if (tentative(k)) {
        info.textContent += ' · Check header position'
        face.setAttribute('stroke', '#ffb438')
        face.setAttribute('stroke-width', 0.24)
        face.setAttribute('stroke-dasharray', '.76 .29')
      }
      if (stripsLed[k]) info.textContent += ' · ' + wireTag(k)
      if (!hole && clr && /^#[a-f0-9]{6}$/i.test(val)) {
        const [r, g, b] = val
          .slice(1)
          .match(/../g)
          .map((x) => parseInt(x, 16))
        ink = r * 0.299 + g * 0.587 + b * 0.114 > 142 ? '#102432' : '#fff'
      }
      const glyph = hole ? '' : sdIndex[k] ? String(sdIndex[k]) : p.sym
      if (text.dataset.ink !== ink + glyph) {
        text.dataset.ink = ink + glyph
        text.replaceChildren()
        if (glyph) vectorText(text, 0, 0, glyph, ink, glyph.length > 2 ? 0.9 : 1.13)
      }
    }
    function addDot(parent, val) {
      const d = document.createElement('i')
      d.style.backgroundColor = val && val !== 'open' ? tone(val) : 'transparent'
      if (!val) d.style.borderStyle = 'dashed'
      if (val === 'open') d.textContent = '×'
      d.setAttribute('aria-hidden', 'true')
      parent.append(d)
    }
    function numberedButton(parent, name, c, fn) {
      const b = newButton(parent, '', fn)
      addDot(b, c)
      const text = document.createElement('span')
      text.textContent = name
      b.append(text)
      b.title = name + ' · ' + (c || 'Unreported')
      return b
    }
    function updateLog() {
      const list = $('holeLog')
      list.replaceChildren()
      const marks = mergedHoles(seatIndex)
      const keys = Object.keys(marks).sort((a, b) => a.localeCompare(b, 'en', { numeric: true }))
      $('holeTally').textContent = keys.length + ' / ' + Object.keys(addressKeys).length + ' holes marked'
      const empty = keys.filter((a) => marks[a] === 'open'),
        leads = keys.filter((a) => marks[a] !== 'open')
      for (const addr of leads) numberedButton(list, addr, marks[addr], () => locateHole(addr))
      if (empty.length) noteLine(list, empty.length + ' empty holes are shown on the map.')
    }
    function jumpToPad(k) {
      if (!spots.has(k)) return
      $('componentColours').open = false
      if (chooser) return chooseOnMap(k)
      const zone = zoneOf(k)
      selectZone({ Mic: 'Mic 1', Mic2: 'Mic 2', Strip: 'RGB', Hub: 'PIO' }[zone] || zone, true)
      inspectSpot(k)
      $('layout').scrollIntoView({ block: 'nearest' })
    }
    function inspectSpot(k) {
      if (chooser) return chooseOnMap(k)
      if (k && plotPins[k]?.address && pinArea === 'Panel' && !guessAt(k)) selectZone(zoneOf(k), true)
      tapSpot(k)
      save()
    }
    function tapSpot(k) {
      if (!spots.has(k)) k = ''
      if (!k) $('holeSearch').value = ''
      if (tapped !== k) previousFrame = null
      tapped = k
      const p = plotPins[k],
        addr = p?.address,
        isHole = !!addr,
        val = p && pinColour(k),
        n = pinByKey.get(k)
      const cursor = $('pinCursor')
      cursor.replaceChildren()
      $('addressError').textContent = ''
      $('holeRecord').hidden = !isHole
      $('pinHelp').hidden = isHole
      $('pinSingle').hidden = true
      $('pinSample').hidden = !p
      $('padTools').hidden = !p || isHole
      if ($('pinInspector').dataset.lastSpot !== k) {
        $('pinInspector').dataset.lastSpot = k
        $('pinInspector').scrollTop = 0
      }
      $('pinKicker').textContent = !p
        ? pinArea === 'Green'
          ? 'Top · jack at top'
          : 'Underside · SD at top'
        : isHole
          ? 'Breadboard · ' + zoneOf(k)
          : pinEnds[k]
            ? 'Far end unknown'
            : 'Component pin'
      $('pinName').textContent = addr || (p ? displayName(k) : 'Read the wire colours')
      $('pinNote').textContent =
        'Tap an end, then Confirm guess to save the pair. Tap a hole to edit its strip.'
      if (!p && ['White', 'Blue', 'Red', 'Green'].includes(pinArea)) {
        $('pinName').textContent = pinArea + ' breadboard'
        $('pinNote').textContent =
          (pinArea === 'Green' ? 'Component side, jack up. ' : '') +
          'Tap a hole to trace a cable or edit the whole strip. A1 is at the top left.'
      }
      if (!p && pinArea === 'White') {
        $('pinNote').textContent = estimatesOn
          ? 'Solid dots show readings. Faint dots with broken edges are guesses from the count. Both ends are selectable.'
          : 'Showing recorded marks and saved pairs. Turn guesses on for provisional matches.'
      }
      if (!p && pinArea === 'Red') {
        $('pinNote').textContent =
          'Tap a plug to review its likely matches. Each coloured strip joins five holes. The two UART directions are provisional.'
      }
      if (!p && pinArea === 'Blue') {
        const link = guessAt(addressKeys['Blue A7']),
          d = guessAt('d.GND')
        const message = [
          d?.saved && d.peer === addressKeys['Blue A8'] ? 'A8 goes to D GND.' : '',
          link?.saved && link.peer === addressKeys['White E5'] ? 'A7 goes to White E5.' : '',
        ]
          .filter(Boolean)
          .join(' ')
        $('pinNote').textContent =
          'A1–5 is 5 V. LED blue → red at A1. Black → brown to Blue ground. PIO V is wired directly to 5 V. A–D 6–10 are ground. ' +
          message +
          (estimatesOn ? ' Faint dots are estimates.' : '')
      }
      if (!p && pinArea === 'White GND') {
        $('pinName').textContent = 'Ground on white'
        $('pinNote').textContent =
          'Tap a pin to trace or change the other end. Tap a hole and choose Edit strip for all five holes.'
      }
      openBand(k)
      targetSummary(k)
      showStripReview(k)
      showTrace(k)
      if (!p) {
        annotatePower('')
        groundSelection('')
        return
      }
      $('pinSample').style.backgroundColor = val && val !== 'open' ? tone(val) : 'transparent'
      $('pinSample').style.borderStyle = val ? 'solid' : 'dashed'
      const [x, y] = under(p)
      if (isHole) {
        const [name, ref] = addr.split(' '),
          ch = ref[0],
          start = Number(ref.slice(1)) <= 5 ? 1 : 6
        $('holeBoard').value = name
        $('holeSearch').value = ref
        const keys = Array.from({ length: 5 }, (_, i) => addressKeys[name + ' ' + ch + (start + i)])
        const [x1, y1] = under(plotPins[keys[0]]),
          [x2, y2] = under(plotPins[keys.at(-1)])
        elSVG(cursor, 'rect', {
          x: x1 - 1.2,
          y: y1 - 1.2,
          width: x2 - x1 + 2.4,
          height: y2 - y1 + 2.4,
          rx: 0.5,
          fill: 'none',
          stroke: '#ffa713',
          'stroke-width': 0.32,
        })
        $('pinNote').textContent =
          (val
            ? val === 'open'
              ? 'Marked empty'
              : titleCase(val) + ' wire'
            : guessAt(k)
              ? 'Assumed hole'
              : 'Hole not read') +
          ' · ' +
          (bandLabel(k) || p.label + ' in the original plan')
        const row = $('holeGroup')
        row.replaceChildren()
        $('holeDetails').textContent = 'Same strip · ' + ch + start + ' to ' + ch + (start + 4)
        for (const key of keys) {
          const button = numberedButton(row, plotPins[key].address.split(' ')[1], pinColour(key), () => {
            tapSpot(key)
            save()
          })
          button.setAttribute('aria-pressed', String(key === k))
        }
        for (const [colour, button] of swatches) button.setAttribute('aria-pressed', String(colour === val))
        $('holeBlank').setAttribute('aria-pressed', String(val === 'open'))
        $('holeClear').disabled = !val
      } else {
        $('pinNote').textContent =
          (val ? (val === 'open' ? 'Reported open' : titleCase(val)) : 'Colour unreported') +
          (pinEnds[k]
            ? ' · Ground lead. Destination still unknown.'
            : n
              ? ' · Lead ' + number(n) + ' in the wiring map.'
              : '')
        for (const [colour, button] of padSwatches)
          button.setAttribute('aria-pressed', String(colour === val))
        $('padEmpty').setAttribute('aria-pressed', String(val === 'open'))
        $('padClear').hidden = !padMarks[k]
        $('padUndo').disabled = !undo.length
        $('padHint').textContent = padMarks[k]
          ? 'Pad mark only. Routes and checks are unchanged.'
          : linkedPad(k)
            ? 'A colour updates this lead at both ends. Mark empty records just this pad.'
            : 'This saves the pad colour without adding a cable.'
        if ((n && included(n)) || pinEnds[k]) {
          $('pinSingle').hidden = false
          const btn = $('tracePin')
          btn.textContent = n ? 'View lead ' + number(n) : 'Add the other end'
          btn.onclick = () => {
            if (!n) return edit(0, k)
            switchPins(false)
            checkedOnly = unchecked = hideComplete = false
            focusLead(n)
          }
        }
      }
      annotatePower(k)
      groundSelection(k)
      if (isHole && seatIndex.has(k) && !bridgeSeats.has(k)) {
        $('holeHint').textContent = 'Colour at this plug. The opposite end keeps its own reading.'
        $('holeBlank').hidden = $('holeClear').hidden = true
      }
      if (padMarks[k])
        $('pinNote').textContent = val === 'open' ? 'Marked empty' : titleCase(val) + ' · pad only'
      for (const [r, stroke, width] of [
        [1.42, '#112934', 0.36],
        [1.42, '#ffb116', 0.24],
      ])
        elSVG(cursor, 'circle', { cx: x, cy: y, r, fill: 'none', stroke, 'stroke-width': width })
    }
    function linkedPad(k) {
      const n = pinByKey.get(k)
      return n && done.has(n) && included(n) && get(n) && base.lines[n]?.state !== 'park' ? n : 0
    }
    function changeShade(n, c) {
      const before = selected,
        next = checkRow({ ...get(n), sleeve: c }, n),
        ref = original(n)
      edits = { ...edits }
      if (ref && !next.fitted && !next.tip && Object.keys(ref).every((a) => ref[a] === next[a]))
        delete edits[n]
      else edits[n] = next
      if (active) {
        mount(true)
        selected = before
      } else projectColours()
    }
    function recordPad(c) {
      const k = tapped,
        p = plotPins[k]
      if (!p || p.address || !spots.has(k) || ignored.has(p.part)) return
      if ((!c && !padMarks[k]) || (c && c !== 'open' && !allowed(palette, c)) || (c && c === pinColour(k)))
        return
      const n = linkedPad(k)
      track()
      padMarks = { ...padMarks }
      delete padMarks[k]
      if (c === 'open') padMarks[k] = c
      else if (c && n) {
        changeShade(n, c)
      } else if (c && pinEnds[k]) pinEnds = { ...pinEnds, [k]: c }
      else if (c) padMarks[k] = c
      refresh()
      save()
    }
    function recordHole(c) {
      const addr = plotPins[tapped]?.address,
        link = bridgeSeats.get(tapped)
      if (link) {
        if (!allowed(palette, c) || link.shade === c) return
        track()
        changeShade(link.n, c)
        refresh()
        save()
        return
      }
      const plug = seatIndex.get(tapped)
      if (plug) {
        if (!realShade(c) || plug.shade === c) return
        track()
        const p = get(plug.n)
        edits = { ...edits, [plug.n]: checkRow({ ...p, tip: { ...p.tip, [tapped]: c } }, plug.n) }
        refreshAssignment()
        return
      }
      if (!addr || (c && c !== 'open' && !allowed(palette, c)) || (holeMarks[addr] || '') === c) return
      track()
      holeMarks = { ...holeMarks }
      if (c) holeMarks[addr] = c
      else delete holeMarks[addr]
      refreshAssignment()
      $('undoWire').disabled = false
    }
    function fitPins() {
      const top = pinArea === 'Green'
      $('topSpots').style.display = top ? '' : 'none'
      $('pinUnder').style.display = top ? 'none' : ''
      $('wide').textContent = 'Panel'

      for (const [k, b] of settings) b.setAttribute('aria-pressed', String(k === pinArea))
      setBox(areas[pinArea])
    }
    function selectZone(name, keep = false) {
      if (!allowed(areas, name)) name = 'Panel'
      previousFrame = null
      pinArea = name
      fitPins()
      const bread = ['White', 'Blue', 'Red', 'Green'].includes(name)
      if (bread || name === 'White GND') $('holeBoard').value = name === 'White GND' ? 'White' : name
      if (chooser && !keep) {
        if (name !== 'Panel') showBoard(name === 'White GND' ? 'White' : name)
        previewTarget('', false)
        return
      }
      if (!keep) {
        tapSpot('')
        $('holeSearch').value = ''
        save()
      }
    }
    function locateHole(raw) {
      const m = String(raw)
        .trim()
        .match(/^(?:(white|red|blue|green)\s*)?([a-w])\s*(10|[1-9])$/i)
      const name = m?.[1] ? titleCase(m[1].toLowerCase()) : $('holeBoard').value
      const key = m && addressKeys[name + ' ' + m[2].toUpperCase() + m[3]]
      if (!key) {
        $('addressError').textContent = 'Use ' + name + ' A1 to ' + (name === 'White' ? 'W' : 'Q') + '10.'
        return
      }
      if (chooser) return chooseOnMap(key)
      selectZone(name === 'White' && pinArea === 'White GND' && isGround(key) ? 'White GND' : name, true)
      tapSpot(key)
      save()
    }
    function switchPins(want, remember = true) {
      if (chooser) cancelTarget()
      if (want && diagram) showDiagram(false)
      $('wide').textContent = want ? 'Panel' : 'Full rig'
      if (want && !pinView) oldBox = view.slice()
      const was = pinView
      pinView = want
      $('rig').dataset.view = want ? 'pins' : 'wire'
      $('pinsMode').setAttribute('aria-pressed', String(want))
      $('wireMode').setAttribute('aria-pressed', String(!want))
      svg.setAttribute(
        'aria-label',
        want
          ? 'Underside by reported pin colour. Choose a board or find a hole by coordinate.'
          : 'Underside wiring map. Select a lead to see its ends.',
      )
      if (want) {
        $('componentColours').open = false
        fitPins()
      } else if (was) {
        if (oldBox) setBox(oldBox)
        else fit()
        if (oldBox) manualViews.set(false, view)
        oldBox = null
      }
      updateContacts()
      if (remember) save()
    }
    function syncPins(byPin) {
      pinByKey = byPin
      bridgeSeats = getBridgeSeats()
      seatIndex = cableSeats()
      rebuildTraces()
      if (!pinView) return
      renderBands()
      for (const k of spots.keys()) updateSpot(k)
      if (tapped && ignored.has(plotPins[tapped].part) && plotPins[tapped].part !== 'partGreen') tapped = ''
      syncStrip()
      tapSpot(tapped)
      updateLog()
    }
    function setupPins() {
      buildSurface()
      powerSurface()
      setupBands()
      setupTargets()
      $('confirmGuess').onclick = $('confirmTarget').onclick = confirmGuess
      $('clearPair').onclick = removeEndPair
      $('showTraces').onclick = () => {
        showTraces = !showTraces
        drawOverview(tapped)
        save()
      }
      $('showPair').onclick = fitTrace
      $('guessSwitch').onclick = toggleEstimates
      for (const name of Object.keys(areas))
        settings.set(
          name,
          newButton($('pinZones'), name === 'Green' ? 'Green · top' : name, () => selectZone(name)),
        )
      for (const c of [
        'black',
        'brown',
        'red',
        'orange',
        'yellow',
        'green',
        'blue',
        'purple',
        'grey',
        'white',
        'pink',
        'turquoise',
      ]) {
        const b = numberedButton($('holePalette'), titleCase(c), c, () => recordHole(c))
        swatches.set(c, b)
        padSwatches.set(
          c,
          numberedButton($('padPalette'), titleCase(c), c, () => recordPad(c)),
        )
      }
      const oldWide = $('wide').onclick
      $('wide').onclick = () => (pinView ? selectZone('Panel') : oldWide())
      $('holeBoard').value = 'White'
      $('holeBoard').onchange = () => {
        const name = $('holeBoard').value,
          ref = $('holeSearch').value
        selectZone(name)
        if (ref) locateHole(name + ' ' + ref)
      }
      $('goHole').onclick = () => locateHole($('holeSearch').value)
      $('holeSearch').onkeydown = (e) => {
        if (e.key === 'Enter') {
          e.preventDefault()
          $('goHole').onclick()
        }
      }
      $('padEmpty').onclick = () => recordPad('open')
      $('padClear').onclick = () => recordPad('')
      $('padUndo').onclick = undoLast
      $('holeClear').onclick = () => recordHole('')
      $('holeBlank').onclick = () => recordHole('open')
      $('pinsMode').onclick = () => switchPins(true)
      $('wireMode').onclick = () => switchPins(false)
    }

    const batch = new Set(),
      quickButtons = new Map(),
      painted = new Set()
    let picking = false,
      allPicked = false,
      anchor = 0,
      lastPaint = '',
      paintContext = ''
    const editableIds = (n) =>
      idsOf(n).filter((t) => included(t) && get(t) && base.lines[t]?.state !== 'park')
    const paintRows = () => shown.filter((n) => editableIds(n).length)
    const narrowColour = () => group !== 'all' || search.value.trim() || fields.some((k) => chosen[k].size)
    function quickTargets() {
      const rows = paintRows()
      const scope = picking
        ? rows.filter((n) => batch.has(n))
        : selected
          ? [selected]
          : allPicked || narrowColour()
            ? rows
            : []
      return [...new Set(scope.flatMap(editableIds))]
    }
    function resetPainter() {
      batch.clear()
      picking = allPicked = false
      anchor = 0
      lastPaint = ''
      paintContext = ''
    }
    function selectPaintRow(id, event = {}) {
      const n = rootId(id)
      if (!picking && !event?.ctrlKey && !event?.metaKey && !event?.shiftKey) {
        resetPainter()
        return false
      }
      if (!shown.includes(n) || !editableIds(n).length) return true
      if (!picking) {
        picking = true
        allPicked = false
        if (selected && editableIds(selected).length) {
          batch.add(selected)
          anchor = selected
        }
        selected = 0
      }
      lastPaint = ''
      const a = shown.indexOf(anchor),
        b = shown.indexOf(n)
      if (event?.shiftKey && a >= 0) {
        for (const v of shown.slice(Math.min(a, b), Math.max(a, b) + 1))
          if (editableIds(v).length) batch.add(v)
      } else if (batch.has(n)) batch.delete(n)
      else batch.add(n)
      anchor = n
      refresh()
      return true
    }
    function quickSync() {
      const key = [active, logical, axis, group, shown.join(',')].join('|')
      if (paintContext && key !== paintContext) resetPainter()
      paintContext = key
      const count = paintRows().length,
        targets = quickTargets(),
        total = targets.length
      const all = !picking && !selected && total > 0
      $('paintAll').textContent = 'All shown · ' + count
      $('paintAll').disabled = $('paintPick').disabled = !count
      $('paintAll').setAttribute('aria-pressed', String(all))
      $('paintPick').setAttribute('aria-pressed', String(picking))
      $('paintPick').textContent = picking ? 'Picked · ' + batch.size : 'Pick several'
      $('paintUndo').disabled = !undo.length
      const shades = new Set(targets.map((n) => get(n).sleeve))
      const common = shades.size === 1 ? [...shades][0] : ''
      const hint = $('paintHint')
      const label = total === 1 ? 'Lead ' + number(targets[0]) : total + ' leads'
      const adds = common ? ' · ' + titleCase(common) : total ? ' · Mixed colours' : ''
      hint.textContent =
        lastPaint ||
        (picking && !total
          ? 'Tap rows, then a colour. Shift selects a range.'
          : total
            ? label + adds + ' · Tap a colour to apply.'
            : !count
              ? 'No editable wires here.'
              : selected
                ? 'This pin stays open.'
                : 'Choose a row, All shown or Pick several.')
      for (const [k, b] of quickButtons) {
        b.disabled = !total
        b.setAttribute('aria-pressed', String(k === common))
        b.title = total ? titleCase(k) + ' · ' + label : titleCase(k)
      }
      $('paintCustom').disabled = !total
      if (common) $('paintCustom').value = tone(common)
      list.classList.toggle('picking', picking)
      for (const n of shown) {
        const el = $('wire-' + n),
          yes = batch.has(n)
        el.dataset.picked = yes ? 'yes' : 'no'
        el.dataset.paintable = editableIds(n).length ? 'yes' : 'no'
        if (picking) el.setAttribute('aria-pressed', String(yes))
        const colours = idsOf(n).map((t) => spec.lines[t].color)
        const dot = el.querySelector('.dotkey')
        if (dot?.style) {
          dot.style.background =
            colours.length > 1 && colours[0] !== colours[1]
              ? 'linear-gradient(90deg,' + colours[0] + ' 50%,' + colours[1] + ' 50%)'
              : colours[0]
          dot.title = idsOf(n)
            .map((t) => number(t) + ' · ' + spec.lines[t].sleeve)
            .join(' / ')
        }
      }
    }
    function paintLeads(sleeve) {
      const target = quickTargets()
      if (!target.length || !(allowed(palette, sleeve) || /^#[0-9a-f]{6}$/i.test(sleeve))) return
      const ids = target.filter((n) => get(n).sleeve !== sleeve)
      if (!ids.length) {
        $('paintHint').textContent = 'Already ' + titleCase(sleeve) + ' · no changes.'
        return
      }
      const keep = selected,
        wasActive = active,
        scroll = list.scrollTop,
        copy = { ...edits }
      for (const n of ids) {
        const p = { ...get(n), sleeve },
          ref = original(n)
        if (ref && !p.fitted && !p.tip && Object.keys(ref).every((k) => p[k] === ref[k])) delete copy[n]
        else copy[n] = checkRow(p, n)
      }
      track()
      edits = copy
      if (diagram) showDiagram(false)
      if (wasActive) {
        mount(true)
        selected = keep
      } else projectColours()
      refresh()
      list.scrollTop = scroll
      lastPaint = titleCase(sleeve) + ' applied to ' + ids.length + (ids.length === 1 ? ' lead.' : ' leads.')
      $('paintHint').textContent = lastPaint
    }
    function setupPalette() {
      const tray = $('paintTray')
      for (const name of [
        'black',
        'brown',
        'red',
        'orange',
        'yellow',
        'green',
        'turquoise',
        'blue',
        'purple',
        'pink',
        'grey',
        'white',
      ]) {
        const b = document.createElement('button')
        b.type = 'button'
        b.setAttribute('aria-label', 'Use ' + name)
        b.dataset.shade = name
        b.style.setProperty('--sw', tone(name))
        b.onclick = () => paintLeads(name)
        tray.append(b)
        quickButtons.set(name, b)
      }
      const custom = document.createElement('input')
      custom.type = 'color'
      custom.id = 'paintCustom'
      custom.value = '#8f4591'
      custom.title = 'Custom colour'
      custom.setAttribute('aria-label', 'Choose a custom wire colour')
      custom.onchange = () => paintLeads(custom.value)
      tray.append(custom)
      $('paintUndo').onclick = undoLast
      $('paintAll').onclick = () => {
        resetPainter()
        selected = 0
        allPicked = true
        refresh()
        fit()
      }
      $('paintPick').onclick = () => {
        const on = !picking,
          prior = selected
        resetPainter()
        picking = on
        if (on) {
          if (prior && editableIds(prior).length) {
            batch.add(prior)
            anchor = prior
          }
          selected = 0
        }
        refresh()
        fit()
      }
    }
    function projectColours() {
      if (active) return
      spec.lines = bag(
        base.order.map((n) => {
          const ref = base.lines[n],
            sleeve = get(n)?.sleeve ?? ref.sleeve
          return [n, { ...ref, sleeve, color: tone(sleeve) }]
        }),
      )
      spec.groups = base.groups
      for (const k of spec.colourKeys) {
        const group = base.groups[k]
        const nums = base.order.filter((n) => {
          const col = spec.lines[n].sleeve
          return (allowed(palette, col) ? col : 'custom') === group.shade
        })
        spec.groups[k] = { ...group, nums }
        byKey[k] = new Set(nums)
      }
      for (const n of base.order) {
        const r = spec.lines[n],
          btn = $('wire-' + n)
        const end = btn.querySelector('.leadtext .end')
        if (end) end.textContent = r.end + ' · ' + r.sleeve
        btn.classList.toggle('twinEdited', base.lines[n].sleeve !== r.sleeve)
      }
      rebuildSearch()
      const preserved = [...chosen.length]
      setSizes()
      for (const k of preserved) if (lengths.includes(k)) chosen.length.add(k)
    }

    function bind() {
      setupPalette()
      setupContacts()
      setupPins()
      bindHand()
      $('amberPins').onclick = () => {
        amber = !amber
        paintPins()
        save()
      }
      $('twClose').onclick = close
      $('editWire').onclick = chooseLead
      $('asBuilt').onclick = () => mode(true)
      $('reviewEdits').onclick = changes
      $('undoWire').onclick = undoLast
      $('newWire').onclick = $('moreWire').onclick = () => edit(0)
      $('showGP26').onclick = () => {
        checkedOnly = unchecked = false
        if (!active) mount(true)
        browse('step15')
      }
      $('pairGuide').onclick = micView
      $('saveBench').onclick = exportBench
      $('saveOptions').onclick = more
      $('fileOpen').onclick = filePicker
      $('greenPins').onclick = () => {
        green = !green
        paintPins()
        save()
      }
      $('csvDownload').onclick = (() => {
        const prev = $('csvDownload').onclick
        return () => (active ? exportActual() : prev())
      })()
    }
    return {
      demoTrace() {
        switchPins(true, false)
        selectZone('Panel', true)
        tapSpot('a.3')
        save()
        playPin(3)
        $('rig').scrollIntoView({ block: 'start' })
      },
      get active() {
        return active
      },
      get pinMode() {
        return pinView
      },
      tapSpot,
      inspectSpot,
      fitPins,
      switchPins,
      get index() {
        return index
      },
      modified: changed,
      drawn: (n) => painted.has(n),
      resetPainter,
      selectPaintRow,
      base,
      save,
      track,
      init,
      start,
      config,
      draw,
      after,
      info,
      peers,
      mode,
    }
  }

  svg.addEventListener('pointerdown', (e) => {
    if (e.button !== 0 || drag) return
    drag = {
      spot: e.target.closest('[data-touch]')?.dataset.touch,
      id: e.pointerId,
      x: e.clientX,
      y: e.clientY,
      part: e.target.closest('[data-part]')?.dataset.part,
      wire:
        e.target.closest('[data-direct]')?.dataset.direct || e.target.closest('[data-step]')?.dataset.step,
      moved: false,
    }
    svg.setPointerCapture(e.pointerId)
  })
  svg.addEventListener('pointermove', (e) => {
    if (!drag || drag.id !== e.pointerId) return
    const mx = e.clientX - drag.x,
      my = e.clientY - drag.y
    if (!drag.moved && Math.hypot(mx, my) < 4) return
    drag.moved = true
    drag.x = e.clientX
    drag.y = e.clientY
    const [x, y, w, h] = view,
      scale = svg.getScreenCTM().a
    moveTo([x - mx / scale, y - my / scale, w, h])
  })
  svg.addEventListener('pointerup', (e) => {
    if (!drag || drag.id !== e.pointerId) return
    if (twin?.pinMode) {
      if (!drag.moved) {
        const pin = drag.spot
        twin.inspectSpot(pin || '')
        if (pin) playPin(Object.keys(spec.pins).indexOf(pin) + 1)
      }
      drag = null
      return
    }
    if (!drag.moved && drag.wire) toggleWire(+drag.wire, e)
    else if (!drag.moved && drag.part) browse(drag.part)
    drag = null
  })
  svg.addEventListener('lostpointercapture', () => {
    drag = null
  })
  svg.addEventListener('keydown', (e) => {
    if (['+', '=', '-', 'Escape', '0', 'ArrowLeft', 'ArrowRight'].includes(e.key)) e.preventDefault()
    if (e.key === '+' || e.key === '=') zoom(0.68)
    if (e.key === '-') zoom(1 / 0.68)
    if (twin?.pinMode) {
      if (e.key === 'Escape') twin.tapSpot('')
      if (e.key === '0') twin.fitPins()
      return
    }
    if (e.key === 'Escape') {
      selected = 0
      refresh()
    }
    if (e.key === '0') fit()
    if (e.key === 'ArrowLeft') cycle(-1)
    if (e.key === 'ArrowRight') cycle(1)
  })
  configure('step1')
  if (twin) twin.start()
  const audio = ProbeSound.mount(document, () => [
    ProbeSound.note(60, 0),
    ProbeSound.note(67, 0.14),
    ProbeSound.note(72, 0.28),
  ])
  $('tryTrace').onclick = () => twin.demoTrace()
  function playPin(i) {
    const pitch = ProbeSound.degree(i % 10)
    audio.play(() => [ProbeSound.note(pitch, 0, 0.18), ProbeSound.note(pitch + 7, 0.08, 0.23)])
  }
})()
