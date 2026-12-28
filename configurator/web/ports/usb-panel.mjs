import { shownMode, routeName, usbPairs } from '../model/usb.mjs'

const $ = (id) => document.getElementById(id)
function el(tag, label, cls = '') {
  const node = document.createElement(tag)
  node.className = cls
  node.textContent = label
  return node
}
function field(name, id, options, value, disabled, update) {
  const label = el('label', name)
  const input = el('select', '')
  input.id = id
  for (const [key, title] of options) input.add(new Option(title, key))
  if (![...input.options].some((o) => o.value === value))
    input.add(new Option('Unavailable · ' + value, value))
  input.value = value
  input.disabled = disabled
  input.onchange = () => update(input.value)
  label.append(input)
  return label
}
function input(name, id, value, placeholder, disabled, update) {
  const label = el('label', name)
  const n = el('input', '')
  n.id = id
  n.disabled = disabled
  n.placeholder = placeholder
  n.value = value ?? ''
  n.onchange = () => update(n.value.trim() || undefined)
  label.append(n)
  return label
}
function title(port) {
  return port.id + ' · USB ' + (port.role === 'device' ? 'Device' : 'Host')
}
export function usbControls(
  { d, check, h, disabled, select, commit },
  target,
  preview,
  refresh,
  focus,
) {
  const area = $('usb-controls'),
    cards = $('usb-routes'),
    edits = $('usb-editor')
  for (const n of [area, cards, edits]) n.replaceChildren()
  const plan = check.usb.get(target)
  const entry = d.components.find((c) => c.id === target)
  function apply(c, values, processor = target) {
    const active = document.activeElement?.id
    focus(processor)
    commit({
      ...d,
      components: d.components.map((item) =>
        item === c ? { ...c, ...values } : item,
      ),
    })
    if (active) $(active)?.focus({ preventScroll: true })
  }
  if (plan?.ports.length) {
    const { selector } = plan
    const m = shownMode(plan, preview)
    if (selector) {
      const row = el('div', '', 'usb-toolbar')
      row.append(
        field(
          'Saved setting',
          'usb-setting',
          [
            ['detect', 'Detect at boot · ' + selector.pin],
            ['low', 'Expect ' + selector.id + ' low'],
            ['high', 'Expect ' + selector.id + ' high'],
          ],
          plan.expected ?? 'detect',
          disabled,
          (value) => {
            preview.delete(target)
            apply(entry, { usbMode: value })
          },
        ),
      )
      const group = el('div', '', 'usb-toggle')
      group.setAttribute('role', 'group')
      group.setAttribute('aria-label', 'Simulate ' + selector.id)
      group.append(el('span', 'Preview ' + selector.id))
      for (const level of ['low', 'high']) {
        const b = el('button', level === 'low' ? 'Low' : 'High')
        b.id = 'usb-' + level
        b.setAttribute('aria-pressed', String(m.id === level))
        b.onclick = () => {
          preview.set(target, level)
          refresh()
          $(b.id).focus({ preventScroll: true })
        }
        group.append(b)
      }
      row.append(group)
      const mismatch = plan.expected && plan.expected !== m.id
      const note = el(
        'small',
        mismatch
          ? 'Preview only. This position differs from the jumper setting expected at startup.'
          : 'Preview changes the drawing only. ' +
              selector.pin +
              ' reads ' +
              selector.net +
              ' at startup.',
        mismatch ? 'usb-alert' : '',
      )
      note.setAttribute('aria-live', 'polite')
      const summary = el(
        'strong',
        m.paths.map((r) => r.id + ' · ' + routeName(r)).join('   /   '),
        'usb-summary',
      )
      row.insertBefore(summary, group)
      area.append(row, note)
    } else {
      area.append(
        el('strong', 'Fixed wiring'),
        el('small', 'These data paths stay the same at startup.'),
      )
    }
    for (const port of plan.ports) {
      const path = m.paths.find((r) => r.id === port.id)
      const off = path.controller === 'disconnected'
      const card = el('div', '', off ? 'usb-card inactive' : 'usb-card')
      const line = el('div', '', 'usb-row')
      line.append(
        el('strong', title(port)),
        el('span', routeName(path), 'usb-chip'),
      )
      const way = off
        ? 'Data pair isolated'
        : path.via
          ? 'Data via ' + path.via.join(' → ')
          : ''
      card.append(
        line,
        el(
          'small',
          [
            port.connector,
            way,
            'VBUS ' +
              port.vbus +
              (port.sense ? ' · sense on ' + port.sense : ''),
          ]
            .filter(Boolean)
            .join(' · '),
        ),
        el('small', port.power),
      )
      cards.append(card)
    }
  } else {
    area.append(
      el('strong', 'Plan a USB connection'),
      el(
        'small',
        'Add a USB Device or USB Host from the component library, then choose its controller here.',
      ),
    )
  }
  const added = d.components.filter((c) => check.resolved.get(c.id)?.usbPort)
  if (added.length) edits.append(el('strong', 'Added USB ports'))
  for (const c of added) {
    const port = check.resolved.get(c.id).usbPort
    const route = c.usb
    const routes = [['', 'Choose a controller…']]
    for (const [id, p] of check.resolved) {
      if (p.type !== 'board') continue
      for (const kind of ['native', 'pio'])
        if (p.usb?.add?.[kind]?.includes(port.role))
          routes.push([
            id + ':' + kind,
            id + ' · ' + (kind === 'native' ? 'Native USB' : 'PIO USB'),
          ])
    }
    const row = el('div', '', 'usb-assignment')
    const name = el('button', title({ ...port, id: c.id }))
    name.title = 'Open component and profile'
    name.onclick = () => select(c.id)
    row.append(
      name,
      field(
        'Processor and controller',
        'usb-route-' + c.id,
        routes,
        route ? route.processor + ':' + route.controller : '',
        disabled || (routes.length === 1 && !route),
        (value) => {
          const [processor, controller] = value.split(':')
          const keep =
            controller === route?.controller ? route : { power: route?.power }
          apply(
            c,
            { usb: value ? { ...keep, processor, controller } : undefined },
            processor || target,
          )
        },
      ),
    )
    if (route?.controller === 'pio') {
      const pairs = usbPairs(check.resolved.get(route.processor))
      const owner = h.processors.find((cpu) => cpu.id === route.processor)
      const choices = pairs.map(({ dp, dm }) => {
        const busy = owner?.gpio.some(
          (row) =>
            [dp, dm].includes(row.pin) &&
            row.users.some((u) => u.connection !== 'USB.' + c.id),
        )
        return [dp, dp + ' / ' + dm + (busy ? ' · in use' : '')]
      })
      row.append(
        field(
          'D+ / D−',
          'usb-pins-' + c.id,
          [['', 'Choose pins…'], ...choices],
          route.pins?.dp ?? '',
          disabled,
          (value) => {
            const pins = pairs.find((pair) => pair.dp === value)
            apply(c, { usb: { ...route, pins } }, route.processor)
          },
        ),
      )
    }
    if (route) {
      const socket =
        route.controller === 'native' &&
        check.resolved.get(route.processor)?.usb?.add?.socket
      if (!socket)
        row.append(
          input(
            'Connector',
            'usb-connector-' + c.id,
            route.connector,
            port.connector,
            disabled,
            (connector) =>
              apply(c, { usb: { ...route, connector } }, route.processor),
          ),
        )
      row.append(
        input(
          'VBUS ' + port.vbus,
          'usb-power-' + c.id,
          route.power,
          port.power,
          disabled,
          (power) => apply(c, { usb: { ...route, power } }, route.processor),
        ),
      )
    }
    if (routes.length === 1)
      row.append(
        el(
          'small',
          'This board has no additional USB ' +
            port.role +
            ' route. Use a board with exposed USB capabilities.',
        ),
      )
    if (route && target !== route.processor && check.usb.has(route.processor)) {
      const go = el('button', 'View ' + route.processor)
      go.onclick = () => {
        focus(route.processor)
        refresh()
      }
      row.append(go)
    }
    edits.append(row)
  }
  const problems = h.review.filter((s) => /\bUSB\b/i.test(s))
  if (problems.length) {
    const alert = el('div', '', 'usb-alert')
    alert.setAttribute('role', 'status')
    for (const msg of problems) alert.append(el('div', msg))
    area.append(alert)
  }
}
