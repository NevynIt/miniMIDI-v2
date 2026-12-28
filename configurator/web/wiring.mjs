import { flexibleGroups } from './model/pio.mjs'
import {
  busPath,
  upstream,
  busTitle,
  partName,
  hex,
  position,
} from './bus-view.mjs'
import * as model from './model/index.mjs'

const names = {
  i2c: 'I²C',
  spi: 'SPI',
  i2s: 'I²S',
  tdm: 'TDM',
  sdio: 'SDIO',
  gpio: 'GPIO',
}
// Preserve the catalogue's preferred order within each set of pairs.
function adjacent({ sda, scl } = {}) {
  const first = /^(.*?)([0-9]+)$/.exec(sda ?? '')
  const second = /^(.*?)([0-9]+)$/.exec(scl ?? '')
  return !!(
    first &&
    second &&
    first[1] === second[1] &&
    Number(second[2]) === Number(first[2]) + 1
  )
}
function tag(type, text = '', cls = '') {
  const el = document.createElement(type)
  el.textContent = text
  el.className = cls
  return el
}
function action(text, run, cls = '') {
  const el = tag('button', text, cls)
  el.onclick = run
  return el
}
function field(name, values, value, change) {
  const label = tag('label', name)
  const select = tag('select')
  for (const entry of values) {
    const [key, title] = Array.isArray(entry) ? entry : [entry, entry]
    select.add(new Option(title, key))
  }
  if (value !== undefined) select.value = value
  if (change) select.onchange = () => change(select.value)
  label.append(select)
  return label
}
function uid(base, list) {
  let id = base,
    n = 2
  while (list.some((item) => item.id === id)) id = base + '-' + n++
  return id
}
function without(d, buses, links) {
  return {
    ...d,
    buses: d.buses.filter((b) => !buses.includes(b)),
    connections: d.connections.filter((c) => !links.includes(c)),
  }
}
function removable(d, links, notice) {
  const branch = d.buses.find(
    (b) => b.via && links.some((c) => c.id === b.via.connection),
  )
  if (branch) {
    notice(
      'Remove or reroute branch ' +
        branch.id +
        ' before disconnecting its switch.',
    )
    return false
  }
  const lock = d.locks.find((l) => links.some((c) => c.id === l.connection))
  if (lock) {
    notice(
      'Unlock ' +
        lock.connection +
        ' · ' +
        lock.signal.toUpperCase() +
        ' before removing its wiring.',
    )
    return false
  }
  return (
    !links.length ||
    confirm(
      'Remove these connections and their pin assignments? ' +
        links.map((c) => c.id).join(', '),
    )
  )
}
export function detach(d, id, notice) {
  const buses = d.buses.filter((b) => b.controller === id)
  const links = d.connections.filter(
    (c) => c.component === id || buses.some((b) => c.bus === b.id),
  )
  if (!removable(d, links, notice)) return
  return without(d, buses, links)
}

export function wiring(
  root,
  d,
  profiles,
  check,
  invalid,
  commit,
  notice,
  view,
  showBus,
) {
  const expanded = new Set(
    [...root.querySelectorAll('details[open]')].map((e) => e.id),
  )
  const prior = new Map(
    [...root.querySelectorAll('select[data-choice]')].map((e) => [
      e.dataset.choice,
      e.value,
    ]),
  )
  root.replaceChildren()
  if (!model.options) {
    root.append(
      tag(
        'p',
        'Wiring requires the bus checker and matching board library. You can still edit components and YAML.',
      ),
    )
    return
  }
  if (!d.components.length && !d.buses.length && !d.connections.length) {
    root.append(tag('p', 'Choose a board to start planning buses and pins.'))
    return
  }
  const panel = tag('fieldset')
  panel.disabled = invalid
  root.append(
    tag(
      'p',
      invalid
        ? 'Repair Design YAML to resume wiring.'
        : 'Plan signal paths here. Lock a wire to prevent changes. Locks do not mark assembly or verify hardware.',
    ),
    panel,
  )

  function details(parent, id, title) {
    const item = tag('details')
    item.id = id
    item.open = expanded.has(id)
    item.append(tag('summary', title))
    parent.append(item)
    return item
  }
  function remember(label, key) {
    const select = label.lastChild
    select.dataset.choice = key
    if ([...select.options].some((o) => o.value === prior.get(key)))
      select.value = prior.get(key)
    return select
  }
  function apply(make, focus) {
    try {
      commit(make())
    } catch (error) {
      notice(error.message)
      wiring(root, d, profiles, check, invalid, commit, notice, view, showBus)
    }
    const el = document.getElementById(focus)
    if (!el) return
    for (let n = el; n; n = n.parentElement)
      if (n.tagName === 'DETAILS') n.open = true
    const target = el.matches('details') ? el.firstChild : el
    target.focus({ preventScroll: true })
    target.scrollIntoView({ block: 'nearest' })
  }
  const hidden = view.hidden
  const exposed = (b) =>
    hidden.get(b.controller)?.ports.find((p) => p.bus === b.id)
  const visible = (b) => !hidden.has(b.controller) || exposed(b)
  const boards = d.components.filter(
    (c) => !hidden.has(c.id) && check.resolved.get(c.id)?.type === 'board',
  )
  if (boards.length) {
    const tools = tag('div', '', 'wire-tools')
    const controller = field(
      'Controller',
      boards.map((c) => c.id),
      boards.find((c) => c.id === d.primary)?.id,
    )
    const type = field('Bus type', Object.entries(names))
    const owner = remember(controller, 'controller'),
      protocol = remember(type, 'protocol')
    const create = action(
      'Add bus',
      () => {
        const bus = {
          id: uid(protocol.value, d.buses),
          type: protocol.value,
          controller: owner.value,
        }
        apply(() => ({ ...d, buses: [...d.buses, bus] }), 'bus-' + bus.id)
      },
      'positive',
    )
    create.id = 'add-bus'
    tools.append(controller, type, create)
    panel.append(tools)
  } else
    panel.append(
      tag(
        'p',
        hidden.size
          ? 'Expand a group in Diagram to edit internal buses.'
          : 'No physical board selected. Logical targets need no GPIO assignments.',
      ),
    )

  const options = new Map(
    d.connections.map((c) => [c.id, model.options(d, profiles, c.id)]),
  )
  function relevant(issue, c) {
    return (
      issue.connection === c.id ||
      issue.message.includes(c.component + '.' + c.port) ||
      issue.message.startsWith(c.id + ' ') ||
      issue.message.startsWith(c.bus + '.')
    )
  }
  const portFor = (c) =>
    check.resolved.get(c.component)?.ports.find((p) => p.id === c.port)
  function branchControls(bus, box) {
    const paths = [['', 'Direct controller']]
    const targets = new Map()
    for (const link of d.connections) {
      const port = portFor(link)
      if (!port?.channels || link.bus === bus.id) continue
      const parent = d.buses.find((b) => b.id === link.bus)
      if (!parent || parent.controller !== bus.controller) continue
      for (let channel = 0; channel < port.channels; channel++) {
        const key = link.id + ':' + channel
        targets.set(key, { connection: link.id, channel })
        paths.push([
          key,
          link.component + ' channel ' + channel + ' · ' + parent.id,
        ])
      }
    }
    const selected = bus.via.connection + ':' + bus.via.channel
    if (!targets.has(selected))
      paths.push([selected, 'Unavailable · ' + selected])
    const path = field('Upstream path', paths, selected)
    const change = action('Change path', () => {
      const key = path.lastChild.value
      if (key === selected) return
      if (
        !confirm(
          'Change the upstream path for ' +
            bus.id +
            '? Check downstream pins before connecting.',
        )
      )
        return
      apply(() => {
        const next = structuredClone(d)
        const target = next.buses.find((b) => b.id === bus.id)
        if (key) target.via = targets.get(key)
        else delete target.via
        return next
      }, box.id)
    })
    const tools = tag('div', '', 'wire-tools')
    tools.append(path, change)
    box.append(tools)
  }

  function participant(parent, bus, c) {
    const opts = options.get(c.id)
    const port = check.resolved
      .get(c.component)
      ?.ports.find((p) => p.id === c.port)
    const role = c.clock || port?.role || 'unresolved'
    const route = check.routes.find((r) => r.connection === c.id)
    const box = details(
      parent,
      'link-' + c.id,
      c.component +
        ' · ' +
        c.port +
        ' / ' +
        role +
        ((port?.address?.fixed ?? c.address) !== undefined
          ? ' · Address 0x' + (port?.address?.fixed ?? c.address).toString(16)
          : ''),
    )
    box.className = 'endpoint'
    const body = tag('div', '', 'pin-body')
    box.append(body)
    body.append(
      tag(
        'small',
        c.id +
          ' · Pin group: ' +
          (route?.mode || 'pending') +
          (route?.resource ? ' · ' + route.resource : ''),
      ),
    )
    if (route?.clockResource) {
      body.append(
        tag(
          'p',
          'Shared clock · ' +
            route.clockResource +
            ' / Data · ' +
            route.dataResource,
        ),
      )
    }
    const compatible = d.buses.filter(
      (b) => visible(b) && b.type === bus.type && b.controller !== c.component,
    )
    if (compatible.length > 1) {
      const move = field(
        'Move port to bus',
        compatible.map((b) => [
          b.id,
          busTitle(d, b) +
            ' · ' +
            (busPath(d, b) || partName(check, b.controller, d)),
        ]),
        bus.id,
        (value) => {
          const next = structuredClone(d)
          next.connections.find((x) => x.id === c.id).bus = value
          apply(() => next, box.id)
        },
      )
      move.lastChild.disabled = !!opts.locked.length
      body.append(
        move,
        tag(
          'small',
          'Moving keeps the pin names and rechecks them on the new bus. Unlock all signals first.',
        ),
      )
    }
    const path = tag('span', '', 'path')
    box.firstChild.append(path)
    const signals = [
      ...new Set([
        ...opts.signals,
        ...Object.keys(c.pins),
        ...Object.keys(c.peerPins ?? {}),
      ]),
    ]
    function change(type, value, id, signal) {
      apply(() => model.edit(d, { type, connection: c.id, value, signal }), id)
    }
    if (port?.address?.fixed)
      path.append(tag('span', '0x' + port.address.fixed.toString(16)))
    if (c.address !== undefined && !opts.addresses.includes(c.address)) {
      body.append(
        action('Clear incompatible address 0x' + c.address.toString(16), () =>
          change('address', null, box.id),
        ),
      )
    }
    if (opts.addresses.length) {
      const id = 'address-' + c.id
      const addr = field(
        'I²C address · ' + opts.method,
        [
          ['', 'Choose'],
          ...opts.addresses.map((n) => [n, '0x' + n.toString(16)]),
        ],
        c.address ?? '',
        (v) => change('address', v ? Number(v) : null, id),
      )
      addr.lastChild.id = id
      body.append(addr)
    }
    if (bus.type === 'i2c') {
      const pairs = []
      for (const ctrl of check.resolved.get(bus.controller)?.ports || []) {
        if (!ctrl.native) continue
        for (const sda of ctrl.native.sda)
          for (const scl of ctrl.native.scl)
            pairs.push({ sda, scl, controller: ctrl.id })
      }
      const board = check.resolved.get(bus.controller)?.wiring
      for (const { sda, scl } of flexibleGroups(
        board,
        'i2c',
        opts.signals,
        {},
      )) {
        if (!pairs.some((p) => p.sda === sda && p.scl === scl))
          pairs.push({ sda, scl, controller: 'PIO' })
      }
      if (pairs.length) {
        const id = 'pair-' + c.id
        pairs.sort((a, b) => adjacent(b) - adjacent(a))
        const options = pairs.map(({ controller, sda, scl }) => [
          sda + ':' + scl,
          controller + ' · ' + sda + ' / ' + scl,
        ])
        const selected = c.pins.sda + ':' + c.pins.scl
        const pair = field(
          'Pin pair (SDA / SCL)',
          [['', 'Choose a pair'], ...options],
          options.some(([key]) => key === selected) ? selected : '',
        )
        pair.lastChild.id = id
        const assign = action('Apply pair', () => {
          const [sda, scl] = pair.lastChild.value.split(':')
          if (!scl) return notice('Choose a controller pin pair first.')
          apply(() => {
            let next = d
            for (const [signal, value] of Object.entries({ sda, scl })) {
              if (c.pins[signal] !== value)
                next = model.edit(next, {
                  type: 'pin',
                  connection: c.id,
                  signal,
                  value,
                })
            }
            return next
          }, id)
        })
        const tools = tag('div', '', 'wire-tools')
        tools.classList.add('pin-pair')
        tools.append(pair, assign)
        body.append(
          tools,
          tag(
            'small',
            'Applies to this port only. All participants on the same physical bus must use matching pins.',
          ),
        )
      }
      if (port?.channels) {
        const tools = tag('div', '', 'wire-tools')
        const channel = field(
          'Switch channel',
          Array.from({ length: port.channels }, (_, i) => String(i)),
        )
        const create = action(
          'Add branch',
          () => {
            const n = Number(channel.lastChild.value)
            const existing = d.buses.find(
              (b) => b.via?.connection === c.id && b.via.channel === n,
            )
            if (existing)
              return notice('Channel already exposed on ' + existing.id + '.')
            const branch = {
              id: uid(c.component + '-ch' + n, d.buses),
              type: 'i2c',
              controller: bus.controller,
              via: { connection: c.id, channel: n },
            }
            apply(
              () => ({ ...d, buses: [...d.buses, branch] }),
              'bus-' + branch.id,
            )
          },
          'positive',
        )
        tools.append(channel, create)
        body.append(
          tools,
          tag(
            'small',
            'Different channels isolate devices from each other. Upstream addresses remain visible.',
          ),
        )
      }
    }
    if (bus.type === 'tdm' && port?.role !== 'codec') {
      const clock = field(
        'Peer clock role',
        c.clock
          ? ['follower', 'driver']
          : [['', 'Choose role'], 'follower', 'driver'],
        c.clock ?? '',
        (value) =>
          apply(() => {
            const next = structuredClone(d)
            next.connections.find((x) => x.id === c.id).clock = value
            return next
          }, box.id),
      )
      clock.lastChild.disabled = !!opts.locked.length
      body.append(clock)
    }
    for (const signal of signals) {
      const locked = opts.locked.includes(signal)
      const name = signal.toUpperCase()
      const pin = c.pins[signal]
      const peer = c.peerPins?.[signal]
      const id = 'pin-' + c.id + ':' + signal
      path.append(
        tag(
          'span',
          (pin || '—') +
            ' ─ ' +
            name +
            (c.peerPins ? ' ─ ' + (peer || '—') : '') +
            (locked ? ' • locked' : ''),
        ),
      )
      const row = tag('div', '', 'wire-tools wire-row')
      row.setAttribute('role', 'group')
      row.setAttribute(
        'aria-label',
        c.component + ' · ' + c.port + ' signal ' + name,
      )
      const choices = (current) => [
        ['', 'Unassigned'],
        ...new Set([...opts.pins, ...(current ? [current] : [])]),
      ]
      const input = field(
        bus.controller + ' · ' + name,
        choices(pin),
        pin || '',
        (v) => change('pin', v || null, id, signal),
      )
      input.lastChild.id = id
      input.lastChild.disabled = locked
      row.append(input)
      if (
        bus.type === 'tdm' &&
        port?.role !== 'codec' &&
        check.resolved.get(c.component)?.type === 'board'
      ) {
        const peerInput = field(
          c.component + ' · ' + name,
          [
            ['', 'Unassigned'],
            ...new Set([
              ...(check.resolved.get(c.component)?.wiring?.pins || []),
              ...(peer ? [peer] : []),
            ]),
          ],
          peer || '',
          (v) =>
            apply(() => {
              const next = structuredClone(d)
              const target = next.connections.find((x) => x.id === c.id)
              const pins = (target.peerPins ??= {})
              if (v) pins[signal] = v
              else delete pins[signal]
              return next
            }, id + '-peer'),
        )
        peerInput.lastChild.id = id + '-peer'
        peerInput.lastChild.disabled = locked
        row.append(peerInput)
      }
      const lock = action((locked ? 'Unlock ' : 'Lock ') + name, () =>
        change('lock', !locked, id + '-lock', signal),
      )
      lock.disabled = !locked && !pin
      lock.id = id + '-lock'
      row.append(lock)
      body.append(row)
    }
    for (const issue of check.wiringIssues) {
      if (relevant(issue, c)) {
        body.append(tag('div', issue.message, 'warn'))
      }
    }
    const offers = tag('div')
    offers.setAttribute('aria-live', 'polite')
    const suggest = action('Find suggestions', () => {
      offers.replaceChildren()
      const proposals = model
        .proposals(d, profiles)
        .filter((p) => p.action.connection === c.id)
      if (!proposals.length)
        offers.append(
          tag(
            'p',
            'No local repair found for this port. Check locks, missing pins and other participants.',
          ),
        )
      function preview(proposal) {
        const next = model.edit(d, proposal.action)
        const remaining = new Set(
          model.inspect(next, profiles).issues.map(model.describe),
        )
        const resolved = check.issues
          .map(model.describe)
          .filter((text) => !remaining.has(text))
        const card = tag('div', '', 'proposal')
        const summary =
          proposal.action.type === 'group'
            ? Object.entries(proposal.action.value)
                .map(([signal, pin]) => signal.toUpperCase() + ' → ' + pin)
                .join(' · ')
            : proposal.message
        card.append(
          tag(
            'strong',
            (proposal.resource ? proposal.resource + ' · ' : '') + summary,
          ),
          tag('p', 'Resolves: ' + resolved.join(' · ')),
          action('Accept', () => apply(() => next, box.id), 'positive'),
          action('Decline', () => {
            card.replaceChildren(tag('span', 'Declined. Wiring unchanged.'))
            suggest.focus()
          }),
        )
        offers.append(card)
      }
      if (
        proposals.length > 1 &&
        (bus.type === 'i2c' || proposals.some((p) => p.action.type === 'group'))
      ) {
        const isPair = (item) =>
          item.action.type === 'group' && adjacent(item.action.value)
        proposals.sort((a, b) => isPair(b) - isPair(a))
        const choices = field(
          'Suggested changes',
          proposals.map(({ resource, action, message }, i) => {
            const prefix = resource ? resource + ' · ' : ''
            const text =
              action.type === 'group'
                ? Object.values(action.value).join(' / ')
                : message
            return [i, prefix + text]
          }),
          0,
          (i) => {
            offers.querySelector('.proposal')?.remove()
            preview(proposals[i])
          },
        )
        offers.append(choices)
        preview(proposals[0])
      } else proposals.forEach(preview)
    })
    body.append(suggest, offers)
    body.append(
      action(
        'Disconnect ' + c.component,
        () => {
          if (removable(d, [c], notice))
            apply(() => without(d, [], [c]), parent.id)
        },
        'danger',
      ),
    )
  }
  const searchRows = []
  if (d.buses.length > 4) {
    const tools = tag('div', '', 'wire-tools bus-finder')
    const input = tag('input')
    input.type = 'search'
    input.placeholder = 'Find a bus, board, pin or address'
    input.setAttribute('aria-label', input.placeholder)
    const count = tag('small')
    count.setAttribute('aria-live', 'polite')
    input.oninput = () => {
      const terms = input.value.toLowerCase().trim().split(/\s+/)
      let shown = 0
      for (const [box, value] of searchRows) {
        box.hidden = !terms.every((term) => value.includes(term))
        if (!box.hidden) shown++
      }
      count.textContent = shown + ' / ' + searchRows.length + ' buses'
    }
    tools.append(
      input,
      count,
      action('Show all', () => {
        input.value = ''
        input.oninput()
      }),
    )
    panel.append(tools)
  }
  for (const bus of d.buses) {
    const alias = exposed(bus)
    const all = d.connections.filter((c) => c.bus === bus.id)
    // A folded board keeps every crossing. Internal stack devices remain traceable too.
    const links = all.filter(
      (c) =>
        d.stack ||
        !hidden.has(c.component) ||
        hidden.get(c.component) !== hidden.get(bus.controller),
    )
    if (!visible(bus) && !links.length) continue
    const title = busTitle(d, bus)
    const box = details(
      panel,
      'bus-' + bus.id,
      names[bus.type] +
        ' · ' +
        (alias
          ? hidden.get(bus.controller).name + ' / ' + alias.id + ' · '
          : '') +
        title,
    )
    box.className = 'bus ' + bus.type
    const summary = box.firstChild
    const path = upstream(d, bus)
    const parts = path.steps.map((s) => s.link).filter(Boolean)
    const first = parts[0] ?? links[0]
    const root = path.root?.controller
    const route = check.routes.find((r) => r.connection === first?.id)
    const controller = root && partName(check, root, d)
    const origin =
      path.fault ??
      [
        hidden.get(root)?.id,
        controller,
        bus.type === 'tdm'
          ? 'clock driver'
          : route?.resource && /^(i2c|spi)\d+$/.test(route.resource)
            ? route.resource.toUpperCase().replace('I2C', 'I²C')
            : route?.mode === 'pio'
              ? 'PIO'
              : '',
      ]
        .filter(Boolean)
        .join(' · ')
    const map = tag('span', '', 'wire-route')
    const start = tag('span', origin, 'route-root')
    if (path.fault) start.classList.add('attention')
    if (bus.type === 'i2c' && first)
      start.append(
        tag(
          'span',
          [first.pins.sda, first.pins.scl].filter(Boolean).join(' / '),
        ),
      )
    map.append(start)
    for (const { link, connection, channel } of path.steps) {
      const port = link && portFor(link)
      let name = link ? partName(check, link.component, d) : connection
      if (!/mux/i.test(name)) name += ' MUX'
      const hop = tag('span', name, 'route-mux')
      const addr = hex(port?.address?.fixed ?? link?.address)
      hop.append(
        tag('span', addr || 'Address pending'),
        tag('b', 'channel ' + channel),
      )
      if (!port?.channels || channel >= port.channels)
        hop.classList.add('attention')
      map.append(hop)
    }
    const ends = tag('span', '', 'route-ends')
    const summaryEnds = new Map()
    for (const c of links) {
      const port = portFor(c)
      const address = port?.address?.fixed ?? c.address
      const label =
        c.port === 'descriptor'
          ? (d.stack ? position(c.component).split(' ')[0] + ' ' : '') +
            'EEPROM'
          : partName(check, c.component, d) +
            (port?.channels && !/mux/i.test(partName(check, c.component, d))
              ? ' MUX'
              : '')
      const key =
        c.component + ' ' + (c.port.startsWith('lane') ? 'lanes' : c.port)
      let branch = summaryEnds.get(key)
      if (!branch) {
        branch = tag('span', label, 'branch')
        if (address !== undefined) branch.append(tag('b', hex(address)))
        if (c.port.startsWith('lane'))
          branch.append(
            tag(
              'b',
              links
                .filter(
                  (l) =>
                    l.component === c.component && l.port.startsWith('lane'),
                )
                .map((l) => 'D' + l.port.slice(4))
                .join(' '),
            ),
          )
        ends.append(branch)
        summaryEnds.set(key, branch)
      }
      if (check.wiringIssues.some((i) => relevant(i, c)))
        branch.classList.add('attention')
    }
    if (all.length > links.length)
      ends.append(
        tag(
          'span',
          'Internal · ' +
            all
              .filter((c) => !links.includes(c))
              .map((c) => c.component + '.' + c.port)
              .join(', '),
          'branch',
        ),
      )
    if (!all.length) ends.append(tag('span', 'Add a participant', 'branch'))
    map.append(ends)
    if (all.length || parts.length) {
      const trace = action(
        'Trace',
        (e) => {
          e.preventDefault()
          showBus(bus.id)
        },
        'trace-bus',
      )
      trace.setAttribute('aria-label', 'Trace ' + title + ' in port diagram')
      summary.append(trace)
    }
    summary.append(map)
    const info = tag(
      'small',
      [bus.id, busPath(d, bus)].filter(Boolean).join(' · '),
      'mux-path',
    )
    box.append(info)
    if (bus.via) branchControls(bus, box)
    const findText = [
      summary.textContent,
      info.textContent,
      bus.controller,
      ...all.flatMap((c) => [c.component, c.id, ...Object.values(c.pins)]),
    ]
    searchRows.push([box, findText.join(' ').toLowerCase()])
    for (const c of links) participant(box, bus, c)
    const endpoints = []
    for (const c of d.components) {
      if (hidden.has(c.id) || c.id === bus.controller) continue
      for (const port of check.resolved.get(c.id)?.ports || []) {
        if (
          port.bus !== bus.type ||
          port.role === 'controller' ||
          d.connections.some((x) => x.component === c.id && x.port === port.id)
        )
          continue
        endpoints.push([
          c.id + ':' + port.id,
          c.id + ' · ' + port.id + ' (' + port.role + ')',
        ])
      }
    }
    if (endpoints.length) {
      const tools = tag('div', '', 'wire-tools')
      const target = field('Available port', endpoints)
      const port = remember(target, 'port:' + bus.id)
      tools.append(
        target,
        action(
          'Connect port',
          () => {
            const [component, portId] = port.value.split(':')
            const c = {
              id: uid(component + '-' + portId, d.connections),
              component,
              port: portId,
              bus: bus.id,
              pins: {},
            }
            if (bus.type === 'tdm' && portFor(c)?.role !== 'codec')
              Object.assign(
                c,
                { clock: 'follower' },
                check.resolved.get(component)?.type === 'board'
                  ? { peerPins: {} }
                  : {},
              )
            apply(
              () => ({ ...d, connections: [...d.connections, c] }),
              'link-' + c.id,
            )
          },
          'positive',
        ),
      )
      if (bus.via) {
        const mux = d.connections.find((x) => x.id === bus.via.connection)
        box.append(
          tag(
            'small',
            'Match upstream SDA and SCL: ' +
              (mux?.pins.sda || 'unassigned') +
              ' / ' +
              (mux?.pins.scl || 'unassigned'),
          ),
        )
      }
      box.append(tools)
    } else
      box.append(
        tag(
          'small',
          'No free ' +
            names[bus.type] +
            ' ports. Add a matching component or disconnect an existing port.',
        ),
      )
    box.append(
      action(
        'Remove bus',
        () => {
          if (d.groups.some((g) => g.ports.some((p) => p.bus === bus.id)))
            return notice('Remove this external port under Groups first.')
          if (all.length !== links.length)
            return notice(
              'Expand the group to review its internal connections first.',
            )
          if (removable(d, links, notice))
            apply(() => without(d, [bus], links), 'add-bus')
        },
        'danger',
      ),
    )
  }
  for (const c of d.connections.filter(
    (c) => !d.buses.some((b) => b.id === c.bus),
  )) {
    panel.append(
      tag(
        'p',
        c.id +
          ' refers to missing bus ' +
          c.bus +
          '. Restore the bus in Design YAML or disconnect this port.',
      ),
      action('Disconnect ' + c.id, () => {
        if (removable(d, [c], notice))
          apply(() => without(d, [], [c]), 'add-bus')
      }),
    )
  }
  panel.querySelector('.bus-finder input')?.oninput()
  if (check.wiringIssues.length) {
    const list = tag('div', '', 'wire-alerts')
    list.setAttribute('aria-live', 'polite')
    for (const issue of check.wiringIssues) {
      const affected = d.connections.filter((c) => relevant(issue, c))
      const row = tag('div', issue.message, 'warn')
      for (const c of affected)
        row.append(
          action('Edit ' + c.id, () => {
            const el = document.getElementById('link-' + c.id)
            if (!el) return view.trace(c)
            el.parentElement.hidden = false
            el.parentElement.open = el.open = true
            el.firstChild.focus()
          }),
        )
      list.append(row)
    }
    panel.append(list)
  }
  if (check.fixed.length || check.deferred.length) {
    const notes = details(
      panel,
      'resource-notes',
      'Reservations & firmware choices',
    )
    for (const [label, items] of [
      ['Fixed', check.fixed],
      ['Decide in firmware', check.deferred],
    ]) {
      if (items.length) notes.append(tag('strong', label))
      for (const item of items) notes.append(tag('p', item))
    }
  }
}
