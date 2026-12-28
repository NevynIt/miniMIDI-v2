import { routeName, shownMode } from '../model/usb.mjs'

const sides = (mode) => (mode === 'overview' ? ['pair'] : ['dp', 'dm'])
const data = { pair: 'D±', dp: 'D+', dm: 'D−' }
function portLabel(port) {
  const role = port.role === 'host' ? 'USB Host' : 'USB Device'
  return port.component ? role : port.id + ' · ' + role
}
function from(path, side) {
  const pins = path.pins
  if (side === 'pair') return pins ? pins.dp + ' / ' + pins.dm : routeName(path)
  return (
    (pins?.[side] ?? (path.controller === 'pio' ? '?' : 'PHY')) +
    ' ' +
    data[side]
  )
}

// In the mixed diagram the controller may be folded into its parent board.
// Each socket still has its own labelled termination outside that boundary.
export function usbTerminals(
  plan,
  preview,
  mode,
  host,
  rank,
  name,
  add,
  link,
  focus,
) {
  const m = shownMode(plan, preview)
  for (const port of plan.ports) {
    if (focus && focus !== plan.processor && focus !== port.component) continue
    const path = m.paths.find((r) => r.id === port.id)
    const offline = path.controller === 'disconnected'
    const role = port.role === 'host' ? 'Host' : 'Device'
    const key = plan.processor + '.' + port.id
    const node = add(
      'socket:' + key,
      rank,
      portLabel(port),
      name +
        ' · ' +
        (plan.selector ? plan.selector.id + ' ' + m.id : port.connector),
      offline ? 'inactive' : 'usb',
      {
        usb: plan.processor,
        members: port.component ? [port.component] : [],
        lines: [...(port.component ? [port.id] : []), routeName(path)],
      },
    )
    if (offline || (path.controller === 'pio' && !path.pins)) continue
    for (const side of sides(mode)) {
      const via = path.via?.join(' → ')
      const label =
        via || (path.controller === 'pio' ? 'PIO USB' : 'Native USB')
      link(
        host,
        node,
        from(path, side),
        data[side] + (via ? ' · ' + via : ''),
        label,
        'usb',
        [key, role, routeName(path), via, data[side], port.power]
          .filter(Boolean)
          .join(' · '),
        {
          host: plan.processor,
          pin: path.pins?.[side],
          net: 'usb:' + key + '.' + side,
          dir: 2,
          usb: plan.processor,
        },
      )
    }
  }
}

// Show one physical state at a time. A trace keeps the same net key across
// switch hops, separately for D+ and D− in the pin drawing.
export function usbCircuit(cpu, preview, mode, name, add, link) {
  const plan = cpu.usb
  const m = shownMode(plan, preview)
  const { processor, selector } = plan
  const source = add(
    'cpu:' + processor,
    0,
    name.replace(' processing', ' · Processing'),
    cpu.platform,
    'usb',
    { primary: true },
  )
  const level = m.id === 'high' ? 'High' : 'Low'
  const switches = new Map()
  for (const ref of selector?.switches ?? []) {
    const rank =
      1 + Math.max(0, ...m.paths.map((p) => p.via?.indexOf(ref) ?? -1))
    const node = add(
      'switch:' + processor + '.' + ref,
      rank,
      ref + ' · USB switch',
      selector.id + ' ' + level + ' · ' + selector.net,
      'switch',
    )
    switches.set(ref, { node, rank })
  }
  for (const port of plan.ports) {
    const path = m.paths.find((p) => p.id === port.id)
    const chain = (path.via ?? []).map((ref) => switches.get(ref))
    const rank = chain.length
      ? chain.at(-1).rank + 1
      : path.controller === 'disconnected' && selector
        ? 2
        : 1
    const offline = path.controller === 'disconnected'
    const role = port.role === 'host' ? 'Host' : 'Device'
    const key = processor + '.' + port.id
    const end = add(
      'socket:' + key,
      rank,
      portLabel(port),
      port.connector.length > 12
        ? port.connector
        : port.connector + ' · VBUS ' + port.vbus,
      offline ? 'inactive' : 'usb',
      {
        members: port.component ? [port.component] : [],
        lines: [...(port.component ? [port.id] : []), routeName(path)],
      },
    )
    if (offline || (path.controller === 'pio' && !path.pins)) continue
    const through = [source, ...chain.map((s) => s.node), end]
    const circuit = [
      processor,
      routeName(path),
      ...(path.via ?? []),
      port.id + ' ' + role,
    ].join(' ↔ ')
    for (const side of sides(mode)) {
      const signal = data[side]
      for (let i = 0; i < through.length - 1; i++) {
        const last = i === through.length - 2
        const src = i ? path.via[i - 1] + ' ' + signal : from(path, side)
        const dst = last ? port.id + ' ' + signal : path.via[i] + ' ' + signal
        const label =
          i && !last
            ? 'Data bridge'
            : i
              ? 'USB ' + role
              : path.controller === 'pio'
                ? 'PIO USB'
                : 'Native USB'
        link(
          through[i],
          through[i + 1],
          src,
          dst,
          label,
          'usb',
          circuit + ' · ' + signal,
          {
            host: processor,
            net: 'usb:' + key + '.' + side,
            pin: !i ? path.pins?.[side] : undefined,
            dir: 2,
          },
        )
      }
    }
  }
  if (selector) {
    const trunk = [...switches.values()].sort((a, b) => a.rank - b.rank)
    for (const sw of trunk) {
      const previous = trunk.find((n) => n.rank === sw.rank - 1)
      link(
        previous?.node ?? source,
        sw.node,
        previous ? 'S · ' + level : selector.pin + ' · ' + selector.id,
        'S · ' + level,
        selector.net,
        'switch',
        selector.id +
          ' ' +
          level +
          ' · ' +
          selector.net +
          ' · ' +
          selector.pin +
          ' reads the same signal as ' +
          selector.switches.join(' and ') +
          '.',
        {
          host: processor,
          pin: selector.pin,
          net: processor + '.' + selector.net,
        },
      )
    }
  }
}
