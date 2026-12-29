import { busPath } from './bus-view.mjs'
import * as model from './model/index.mjs'

const $ = (id) => document.getElementById(id)
function el(tag, text = '', cls = '') {
  const n = document.createElement(tag)
  n.textContent = text
  n.className = cls
  return n
}
function button(text, run, cls = '') {
  const b = el('button', text, cls)
  b.onclick = run
  return b
}
function label(text, input) {
  const n = el('label', text)
  n.append(input)
  return n
}
function tick(text, value = false) {
  const box = el('input')
  box.type = 'checkbox'
  box.checked = value
  const n = el('label')
  n.append(box, text)
  return n
}
function textInput(text, value) {
  const input = el('input')
  input.type = 'text'
  input.value = value
  return label(text, input)
}
function select(name, values, value) {
  const s = el('select')
  for (const entry of values) {
    const [key, title] = Array.isArray(entry) ? entry : [entry, entry]
    s.add(new Option(title, key))
  }
  if (values.length && value !== undefined) s.value = value
  return label(name, s)
}
function row(...items) {
  const r = el('div', '', 'controls')
  r.append(...items)
  return r
}
function list(parent, title, entries, empty = 'None recorded') {
  parent.append(el('h3', title))
  if (!entries.length) return parent.append(el('small', empty))
  const ul = el('ul')
  for (const item of entries) ul.append(el('li', item))
  parent.append(ul)
}
const expanded = new Set()
let incoming,
  editing,
  filters = {},
  form
export function resetAssembly() {
  expanded.clear()
  incoming = editing = form = undefined
  filters = {}
}
function reveal(id) {
  const n = $(id)
  if (!n) return
  for (let parent = n; parent; parent = parent.parentElement)
    if (parent.tagName === 'DETAILS') parent.open = true
  n.scrollIntoView({ block: 'start' })
  ;(n.matches('details') ? n.firstChild : n).focus({ preventScroll: true })
}
export function assemblyView(d, refresh) {
  const nested = new Set(d.groups.flatMap((g) => g.groups))
  const roots = d.groups.filter((g) => !nested.has(g.id))
  const hidden = new Map(),
    members = new Set()
  function visit(g, root) {
    for (const id of g.components) {
      members.add(id)
      if (!expanded.has(root.id)) hidden.set(id, root)
    }
    for (const child of g.groups) {
      const group = d.groups.find((x) => x.id === child)
      if (group) visit(group, root)
    }
  }
  for (const g of roots) visit(g, g)
  function trace(c, signal) {
    const controller = d.buses.find((b) => b.id === c.bus)?.controller
    for (const id of [controller, c.component])
      if (hidden.has(id)) expanded.add(hidden.get(id).id)
    refresh()
    const pin = signal && $('pin-' + c.id + ':' + signal)
    reveal(pin && !pin.disabled ? pin.id : 'link-' + c.id)
  }
  function expand(open, id) {
    for (const root of roots) {
      if (id && id !== root.id) continue
      if (open) expanded.add(root.id)
      else expanded.delete(root.id)
    }
    refresh()
  }
  return { roots, hidden, members, trace, refresh, expand }
}

export function groupBlocks(view, check, design, h) {
  for (const g of view.roots) {
    const open = expanded.has(g.id)
    const b = button(
      '',
      () => {
        if (open) expanded.delete(g.id)
        else expanded.add(g.id)
        view.refresh()
        reveal('group-' + g.id)
      },
      'block group',
    )
    b.id = 'group-' + g.id
    b.setAttribute('aria-expanded', open)
    const head = el('strong', g.name)
    head.append(
      el('small', g.id + ' · ' + (open ? 'Hide' : 'Show') + ' internal parts'),
    )
    b.append(head)
    const internal = [...view.hidden]
      .filter(([, owner]) => owner === g)
      .map(([id]) => id)
    if (!open) {
      for (const id of internal)
        b.append(
          el(
            'small',
            id + ' · ' + (check.resolved.get(id)?.name ?? 'Missing profile'),
          ),
        )
      for (const cpu of h.processors.filter(
        (cpu) => internal.includes(cpu.host) && cpu.host !== cpu.id,
      ))
        b.append(el('small', cpu.ref + ' · ' + cpu.platform))
      for (const c of design.connections) {
        const bus = design.buses.find((b) => b.id === c.bus)
        if (
          !bus ||
          internal.includes(c.component) === internal.includes(bus.controller)
        )
          continue
        b.append(
          el(
            'span',
            bus.id +
              ' · ' +
              bus.controller +
              (bus.via ? ' → ' + busPath(design, bus) : '') +
              ' ↔ ' +
              c.component +
              '.' +
              c.port +
              ' · ' +
              Object.entries(c.pins)
                .map(
                  ([s, p]) =>
                    s.toUpperCase() +
                    ' ' +
                    p +
                    (c.peerPins?.[s] ? ' ↔ ' + c.peerPins[s] : ''),
                )
                .join(' · '),
            'port',
          ),
        )
      }
    }
    const issues = check.issues.filter(
      (i) =>
        internal.includes(i.component) ||
        internal.some((id) => i.message?.includes(id + '.')),
    )
    if (issues.length)
      b.append(
        el('span', issues.map(model.describe).join(' · '), 'group-warning'),
      )
    for (const p of g.ports) b.append(el('span', p.id + ' → ' + p.bus, 'port'))
    if (design.stack && /^bay[1-4]h[1-4]$/.test(g.id)) {
      const paths = design.connections.filter((c) =>
        g.components.includes(c.component),
      )
      const names = new Set(
        paths.map((c) =>
          c.bus.startsWith('bay') && c.bus.endsWith('Local')
            ? 'Local I²C'
            : c.bus,
        ),
      )
      b.append(el('span', [...names].join(' · '), 'port'))
    } else if (!g.ports.length)
      b.append(el('span', 'No external ports', 'port'))
    $('blocks').append(b)
  }
}

function groups(ctx) {
  const { d, view, files, download, pick, run, disabled, notice } = ctx
  const root = $('groups')
  const panel = el('fieldset')
  panel.disabled = disabled
  root.replaceChildren(
    el(
      'p',
      'Bundle parts and wiring into one block. Choose which buses other parts can reach.',
    ),
    panel,
  )
  panel.append(
    button('Import group YAML', () =>
      pick(async (file) => {
        const data = await files.readDesign(file)
        if (!data.groups.length)
          throw Error('Choose a hardware design containing a group.')
        incoming = data
        view.refresh()
        reveal('reuse')
      }),
    ),
  )
  const used = new Set(
    [...d.components, ...d.groups, ...d.connections, ...d.buses].map(
      (c) => c.id,
    ),
  )
  function fresh(base) {
    let id = base,
      n = 2
    while (used.has(id)) id = base + '-' + n++
    return id
  }
  if (incoming) {
    const sorted = incoming.groups.filter(
      (g) => !incoming.groups.some((x) => x.groups.includes(g.id)),
    )
    const choice = select(
      'Saved group',
      sorted.map((g) => [g.id, g.name + ' · ' + g.id]),
    )
    const name = textInput('New instance ID', fresh(sorted[0].id))
    const reuse = button(
      'Add to design',
      () =>
        run(() => {
          const next = model.instantiate(
            d,
            incoming,
            choice.lastChild.value,
            name.lastChild.value.trim(),
          )
          incoming = null
          return next
        }, 'diagram'),
      'primary',
    )
    reuse.id = 'reuse'
    panel.append(
      el(
        'p',
        'Copies keep built-in paths, locks and colours. Fit any extra wires and check the new hardware separately. Import matching profiles via Library.',
      ),
      row(choice, name),
      row(
        reuse,
        button('Cancel import', () => {
          incoming = null
          view.refresh()
        }),
      ),
    )
  }
  for (const g of d.groups) {
    const item = el('div', '', 'group-entry')
    item.append(
      el('strong', g.name + ' · ' + g.id),
      el(
        'small',
        g.ports.map((p) => p.id + ' → ' + p.bus).join(', ') ||
          'No external ports',
      ),
    )
    item.append(
      row(
        button('Export group', async () => {
          try {
            download(
              await files.writeDesign(model.extractGroup(d, g.id)),
              g.id + '.yaml',
            )
          } catch (e) {
            notice(e.message)
          }
        }),
        button('Edit ports', () => {
          editing = g.id
          form = null
          view.refresh()
          reveal('group-name')
        }),
      ),
    )
    if (view.roots.includes(g))
      item.append(
        button('Ungroup', () =>
          run(
            () => ({ ...d, groups: d.groups.filter((x) => x !== g) }),
            'diagram',
          ),
        ),
      )
    panel.append(item)
  }
  const current = d.groups.find((g) => g.id === editing)
  const draft = (form ??= {
    name: current?.name || '',
    components: new Set(current?.components),
    groups: new Set(current?.groups),
    ports: new Map(current?.ports.map((p) => [p.bus, p.id])),
  })
  const name = textInput('Group name', draft.name)
  name.lastChild.id = 'group-name'
  name.lastChild.oninput = (e) => (draft.name = e.target.value)
  const ports = el('div')
  if (!current && editing) {
    editing = form = null
    return groups(ctx)
  }
  const eligible = [
    ...d.components
      .filter(
        (c) => !view.members.has(c.id) || current?.components.includes(c.id),
      )
      .map((c) => ['components', c.id]),
    ...(current
      ? d.groups.filter((g) => current.groups.includes(g.id))
      : view.roots
    ).map((g) => ['groups', g.id]),
  ]
  for (const key of ['components', 'groups'])
    for (const id of draft[key])
      if (!eligible.some(([type, value]) => type === key && value === id))
        draft[key].delete(id)
  if (!eligible.length && !current) return
  panel.append(
    el('h3', current ? 'Edit ' + current.id : 'Create a group'),
    name,
    el('h3', 'Include parts or groups'),
  )
  function update() {
    ports.replaceChildren(el('h3', 'External ports'))
    const childBuses = d.groups
      .filter((g) => draft.groups.has(g.id))
      .flatMap((g) => g.ports.map((p) => p.bus))
    const available = d.buses.filter(
      (b) => draft.components.has(b.controller) || childBuses.includes(b.id),
    )
    if (!available.length)
      ports.append(
        el('small', 'Select a board with a bus or a group with exposed ports.'),
      )
    for (const b of available) {
      const choice = tick(
        'Expose ' + b.id + ' on ' + b.controller,
        draft.ports.has(b.id),
      )
      const alias = textInput('Port name', draft.ports.get(b.id) ?? b.id)
      alias.lastChild.disabled = !choice.firstChild.checked
      choice.firstChild.onchange = () => {
        alias.lastChild.disabled = !choice.firstChild.checked
        if (choice.firstChild.checked)
          draft.ports.set(b.id, alias.lastChild.value)
        else draft.ports.delete(b.id)
      }
      alias.lastChild.oninput = (e) => draft.ports.set(b.id, e.target.value)
      ports.append(row(choice, alias))
    }
    return available
  }
  for (const [type, id] of eligible) {
    const choice = tick(
      id + (type === 'groups' ? ' (group)' : ''),
      draft[type].has(id),
    )
    choice.firstChild.disabled = !!current
    choice.firstChild.onchange = () => {
      if (choice.firstChild.checked) draft[type].add(id)
      else draft[type].delete(id)
      update()
    }
    panel.append(choice)
  }
  update()
  const save = button(
    current ? 'Save ports' : 'Create group',
    () =>
      run(() => {
        const title = draft.name.trim()
        if (!title) throw Error('Enter a group name.')
        const group = {
          name: title,
          id:
            current?.id ??
            fresh(
              title
                .replace(/[^a-zA-Z0-9_-]+/g, '-')
                .replace(/^[^a-zA-Z]/, 'group-'),
            ),
          components: [...draft.components],
          groups: [...draft.groups],
          ports: update()
            .filter((b) => draft.ports.has(b.id))
            .map((b) => ({ bus: b.id, id: draft.ports.get(b.id).trim() })),
        }
        if (!group.components.length && !group.groups.length)
          throw Error('Select at least one part.')
        const next = current
          ? { ...d, groups: d.groups.map((g) => (g === current ? group : g)) }
          : model.addGroup(d, group)
        model.validate(next)
        editing = form = null
        return next
      }, 'diagram'),
    'primary',
  )
  panel.append(
    ports,
    el(
      'small',
      'Port names start with a letter. Use letters, numbers, underscores or hyphens.',
    ),
    row(
      save,
      button('Reset form', () => {
        editing = form = null
        view.refresh()
      }),
    ),
  )
}
const palette = [
  'red',
  'orange',
  'yellow',
  'green',
  'blue',
  'purple',
  'pink',
  'brown',
  'grey',
  'black',
  'white',
]
function wires(d) {
  return d.connections.flatMap((c) => {
    const bus = d.buses.find((b) => b.id === c.bus)
    return Object.entries(c.pins).map(([signal, pin]) => {
      const state = model.wireState(d, c.id, signal)
      const locked = d.locks.some(
        (l) => l.connection === c.id && l.signal === signal,
      )
      const from = (bus?.controller || 'Unknown controller') + ' · ' + pin
      const to =
        c.component +
        ' · ' +
        c.port +
        ' · ' +
        (c.peerPins?.[signal] ?? signal.toUpperCase())
      return {
        c,
        signal,
        from,
        to,
        controller: bus?.controller,
        path: busPath(d, bus),
        locked,
        ...state,
      }
    })
  })
}
function checklist(ctx, wires) {
  const all = wires.filter((w) => !w.factory)
  const builtIn = wires.length - all.length
  const { d, disabled, view, run } = ctx
  const root = $('checklist')
  const complete = all.filter((w) => w.connected).length
  root.replaceChildren(
    el(
      'p',
      (builtIn ? builtIn + ' built-in signals connected through PCBs and stack connectors. ' : '') +
        (all.length ? complete + ' of ' + all.length + ' manual wires marked connected. ' : '') +
        (wires.length ? (all.length - complete) + (all.length - complete === 1 ? ' jumper wire to fit. ' : ' jumper wires to fit. ') : '') +
        'Verification needs separate evidence.',
    ),
  )
  if (builtIn) {
    const details = el('details', '', 'kit')
    details.append(el('summary', 'Built-in paths · ' + builtIn))
    for (const w of wires.filter((w) => w.factory)) {
      const trace = button('Trace ' + w.signal.toUpperCase(), () => view.trace(w.c, w.signal))
      trace.setAttribute('aria-label', 'Trace ' + w.c.id + ' ' + w.signal.toUpperCase())
      details.append(row(trace, el('span', w.from + ' → ' + (w.path ? w.path + ' → ' : '') + w.to + ' · ' + w.verification)))
    }
    root.append(details)
  }
  if (!all.length && builtIn) {
    filters = {}
    return
  }
  if (!all.length)
    return root.append(
      el('small', 'Assign pins under Wiring to list individual wires.'),
    )
  const fields = row()
  const items = el('div')
  const summary = el('small')
  summary.setAttribute('role', 'status')
  const choices = {
    component: all
      .flatMap((w) => [w.controller, w.c.component])
      .filter(Boolean),
    signal: all.map((w) => w.signal),
    colour: all.map((w) => w.colour || 'Uncoloured'),
  }
  for (const [key, values] of Object.entries(choices)) {
    if (!values.includes(filters[key])) delete filters[key]
    const control = select(
      'Filter by ' + key,
      [['', 'All'], ...new Set(values)],
      filters[key] || '',
    )
    control.lastChild.onchange = (e) => {
      filters[key] = e.target.value
      draw()
    }
    fields.append(control)
  }
  fields.append(
    button('Clear filters', () => {
      filters = {}
      checklist(ctx, all)
      root.querySelector('select').focus()
    }),
  )
  function draw() {
    items.replaceChildren()
    const visible = all.filter(
      (w) =>
        (!filters.component ||
          [w.controller, w.c.component].includes(filters.component)) &&
        (!filters.signal || filters.signal === w.signal) &&
        (!filters.colour || filters.colour === (w.colour || 'Uncoloured')),
    )
    summary.textContent =
      visible.length +
      ' matching · ' +
      visible.filter((w) => !w.connected).length +
      ' pending'
    for (const w of visible) {
      const { c, signal } = w
      const key = 'wire-' + c.id + ':' + signal
      const item = el('div', '', 'wire-card')
      const line = el('div', '', 'trace')
      line.append(
        el('span', w.from),
        el('b', signal.toUpperCase()),
        el('span', w.to),
      )
      if (palette.includes(w.colour)) line.style.setProperty('--wire', w.colour)
      const mark = tick('Connected', w.connected)
      const colour = select(
        'Wire colour',
        [
          ['', 'Uncoloured'],
          ...new Set([...palette, ...(w.colour ? [w.colour] : [])]),
        ],
        w.colour,
      )
      function progress(control, field) {
        control.id = key + '-' + field
        control.disabled = disabled
        control.onchange = () => {
          const value = field === 'connected' ? control.checked : control.value
          if (field === 'colour' && filters.colour) delete filters.colour
          run(
            () =>
              model.edit(d, {
                type: 'progress',
                connection: c.id,
                signal,
                value: { [field]: value },
              }),
            control.id,
          )
        }
      }
      progress(mark.firstChild, 'connected')
      progress(colour.lastChild, 'colour')
      item.append(
        el(
          'strong',
          (w.path ? w.path + ' → ' : '') +
            c.bus +
            ' · ' +
            (w.connected ? 'Connected' : 'Pending'),
        ),
        line,
        el(
          'small',
          (w.locked ? 'Locked' : 'Unlocked') +
            ' · Verification: ' +
            w.verification,
        ),
        row(
          colour,
          mark,
          button('Trace wire', () => view.trace(c, signal)),
        ),
      )
      items.append(item)
    }
  }
  root.append(fields, summary, items)
  draw()
}
function handoff({ d, check }, all) {
  const root = $('handoff')
  root.replaceChildren(
    el(
      'p',
      d.name +
        ' · ' +
        (check.incomplete ? 'Incomplete design' : 'Design checks clear') +
        '. Based on local profiles. ' + (d.extensions?.verification?.records?.length
          ? 'Review recorded checks before allocating resources.' : 'No hardware tested here.'),
    ),
  )
  list(
    root,
    'Hardware',
    d.components.map((c) => {
      const p = check.resolved.get(c.id)
      return (
        c.id +
        (c.id === d.primary ? ' (primary)' : '') +
        ' · ' +
        (p ? p.name + ' r' + p.revision : 'Missing ' + c.profile) +
        (p && p.revision !== c.revision ? ' · saved r' + c.revision : '')
      )
    }),
  )
  list(
    root,
    'Buses and participants',
    d.buses.map((b) => {
      const endpoints = d.connections
        .filter((c) => c.bus === b.id)
        .map((c) => {
          const port = check.resolved
            .get(c.component)
            ?.ports.find((p) => p.id === c.port)
          const address = port?.address?.fixed ?? c.address
          const route = check.routes.find((r) => r.connection === c.id)
          return (
            c.component +
            '.' +
            c.port +
            ' (' +
            (c.clock || port?.role || 'unknown role') +
            (address ? ' 0x' + address.toString(16) : '') +
            ', ' +
            (route?.mode || 'unresolved') +
            ')' +
            (route?.resource ? ' · ' + route.resource : '') +
            (route?.clockResource
              ? ' · Clock ' +
                route.clockResource +
                ' · Data ' +
                route.dataResource
              : '')
          )
        })
      return (
        b.id +
        ' · ' +
        b.type.toUpperCase() +
        (b.via ? ' · ' + busPath(d, b) : '') +
        ' · ' +
        b.controller +
        ' → ' +
        (endpoints.join(', ') || 'No participant')
      )
    }),
  )
  if (d.groups.length)
    list(
      root,
      'External group ports',
      d.groups.flatMap((g) =>
        g.ports.map((p) => g.name + ' · ' + p.id + ' → ' + p.bus),
      ),
    )
  list(
    root,
    'Locks',
    d.locks.map((l) => {
      const w = all.find(
        (w) => w.c.id === l.connection && w.signal === l.signal,
      )
      return (
        l.connection +
        ' · ' +
        l.signal.toUpperCase() +
        (w ? ' · ' + w.from + ' → ' + w.to : ' · missing wire')
      )
    }),
  )
  list(root, 'Fixed reservations', check.fixed)
  list(root, 'Pending firmware decisions', check.deferred)
  list(
    root,
    'Unresolved checks',
    check.issues.map(model.describe),
    'No issues reported by the design checker.',
  )
  list(
    root,
    'Wire evidence',
    all.map(
      (w) =>
        w.c.bus +
        ' · ' +
        w.signal.toUpperCase() +
        ' · ' +
        w.from +
        ' → ' +
        w.to +
        ' · ' +
        (w.colour || 'Uncoloured') +
        ' · ' +
        (w.factory ? 'Built-in · Connected' : w.connected ? 'Marked connected' : 'Pending') +
        ' · ' +
        w.verification,
    ),
  )
  root.append(
    el(
      'small',
      'Verification labels come from the design file. Review them separately from manual marks.',
    ),
  )
}
export function assembly(ctx) {
  if (!model.wireState) {
    for (const id of ['groups', 'checklist', 'handoff'])
      $(id).textContent = 'Install the assembly model to enable this section.'
    return
  }
  ctx.run = (make, id) => {
    try {
      ctx.commit(make())
      if (id === 'diagram') $('diagram').scrollIntoView()
      else if (id) $(id)?.focus({ preventScroll: true })
    } catch (error) {
      ctx.notice(error.message)
    }
  }
  groups(ctx)
  const all = wires(ctx.d)
  checklist(ctx, all)
  handoff(ctx, all)
  if (ctx.disabled)
    $('handoff').prepend(
      el(
        'div',
        'Showing the last valid design. Repair Design YAML before making changes.',
        'warn',
      ),
    )
}
