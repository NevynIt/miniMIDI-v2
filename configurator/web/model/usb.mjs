// Physical USB routes are local to one processor. A selector chooses all paths
// together. A preview is never an input to inspection or serialization.
export function usbPairs(profile) {
  const pins = profile?.wiring?.pins ?? []
  const free = new Set(pins.filter((p) => !profile.wiring.reserved.includes(p)))
  return [...free]
    .flatMap((dp) => {
      if (!/^GP(0|[1-9]\d*)$/.test(dp)) return []
      const dm = 'GP' + (Number(dp.slice(2)) + 1)
      return free.has(dm) ? [{ dp, dm }] : []
    })
    .sort((a, b) => Number(a.dp.slice(2)) - Number(b.dp.slice(2)))
}

export function shownMode(plan, preview) {
  const level =
    preview?.get(plan.processor) ?? plan.expected ?? plan.selector?.default
  return plan.modes.find((m) => m.id === level) ?? plan.modes[0]
}

export function routeName(path) {
  if (path.controller === 'disconnected') return 'Data disconnected'
  const { dp, dm } = path.pins ?? {}
  return (
    (path.controller === 'pio' ? 'PIO' : 'Native') +
    (dp
      ? ' · ' + dp + ' / ' + dm
      : path.controller === 'pio'
        ? ' · choose pins'
        : ' USB')
  )
}

// The existing wiring checker owns pin conflicts across all buses. Claim
// soldered signals even when the preview disconnects them from a socket.
export function planUSB(d, resolved, claim, issue, fixed, deferred) {
  const plans = new Map()
  for (const c of d.components) {
    const p = resolved.get(c.id)
    if (!p) continue
    const board = p.usb
    if (c.usbMode && !board?.selector)
      issue('usb-mode', c.id + ' has no USB selector. Remove usbMode.')
    if (c.usb && !p.usbPort)
      issue(
        'usb-port',
        c.id + ' needs a USB connector profile to use a USB assignment.',
      )
    if (p.type !== 'board' || !board) continue
    const { selector, ports = [], modes = [{ id: 'fixed', paths: [] }] } = board
    const expected =
      selector && c.usbMode && c.usbMode !== 'detect' ? c.usbMode : undefined
    plans.set(c.id, {
      processor: c.id,
      policy: !selector ? 'fixed' : expected ? 'selectable' : 'detect',
      ...(selector && { selector }),
      ...(expected && { expected }),
      requiredModes: expected ? [expected] : modes.map((m) => m.id),
      ports: [...ports],
      modes: modes.map((m) => ({ ...m, paths: [...m.paths] })),
      signals: [],
    })
  }
  for (const c of d.components) {
    const port = resolved.get(c.id)?.usbPort
    if (!port) continue
    const wire = c.usb
    const plan = plans.get(wire?.processor)
    if (!wire || !plan) {
      issue('usb-unassigned', c.id + ' needs a processor with a USB interface.')
      continue
    }
    const board = resolved.get(wire.processor)
    const { controller, pins } = wire
    const add = board.usb.add
    if (!add?.[controller]?.includes(port.role)) {
      issue(
        'usb-controller',
        wire.processor +
          ' has no additional ' +
          controller +
          ' USB ' +
          port.role +
          ' route for ' +
          c.id +
          '.',
      )
      continue
    }
    if (plan.ports.some((p) => p.id === c.id)) {
      issue(
        'usb-id',
        wire.processor + ' already has a USB port named ' + c.id + '.',
      )
      continue
    }
    if (controller === 'native' && pins)
      issue(
        'usb-native',
        c.id + ' uses dedicated USB pins. Remove the GPIO pair.',
      )
    if (
      controller === 'pio' &&
      !usbPairs(board).some(
        (pair) => pair.dp === pins?.dp && pair.dm === pins?.dm,
      )
    )
      issue(
        'usb-pair',
        c.id + ' USB needs two available consecutive pins, D+ followed by D−.',
      )
    if (
      controller === 'native' &&
      add.socket &&
      wire.connector &&
      wire.connector !== add.socket
    )
      issue(
        'usb-socket',
        c.id + ' uses the fixed USB connector ' + add.socket + '.',
      )
    const connector =
      (controller === 'native' && add.socket) ||
      wire.connector ||
      port.connector
    plan.ports.push({
      ...port,
      id: c.id,
      component: c.id,
      connector,
      power: wire.power ?? port.power,
    })
    for (const m of plan.modes)
      m.paths.push({
        id: c.id,
        controller,
        ...(controller === 'pio' && pins && { pins }),
      })
  }
  for (const plan of plans.values()) {
    const { processor, selector, ports, signals } = plan
    const seen = new Set()
    function use(pin, id, signal, onboard) {
      const connection = 'USB.' + id
      const net = processor + '.' + connection + '.' + signal
      if (seen.has(net + '.' + pin)) return
      seen.add(net + '.' + pin)
      // A switched pair may reach a different terminal in another mode.
      const source =
        onboard && ['D+', 'D−'].includes(signal)
          ? processor + '.USB.' + signal
          : net
      claim(processor, pin, source, connection + '.' + signal, onboard)
      signals.push({ pin, connection, signal })
      fixed.push(processor + '.' + pin + ' carries ' + id + ' ' + signal)
    }
    if (selector) use(selector.pin, selector.id, selector.net, true)
    for (const p of ports) {
      if ((p.role === 'host') !== (p.vbus === 'output'))
        issue(
          'usb-vbus',
          processor +
            '.' +
            p.id +
            ' needs VBUS ' +
            (p.role === 'host' ? 'output' : 'input') +
            ' for its USB role.',
        )
      if (p.sense) use(p.sense, p.id, 'VBUS', !p.component)
    }
    for (const m of plan.modes) {
      const prefix = processor + ' · USB ' + m.id + ' · '
      const native = m.paths.filter((r) => r.controller === 'native')
      if (native.length > 1)
        issue(
          'usb-resource',
          prefix +
            native.map((r) => r.id).join(' and ') +
            ' cannot share one native USB controller.',
        )
      const occupied = new Set()
      for (const route of m.paths) {
        const port = ports.find((p) => p.id === route.id)
        if (route.pins) {
          const { dp, dm } = route.pins
          if (
            route.controller === 'pio' &&
            !port.component &&
            (!/^GP\d+$/.test(dp) || dm !== 'GP' + (Number(dp.slice(2)) + 1))
          )
            issue(
              'usb-pair',
              prefix + route.id + ' needs consecutive PIO USB pins.',
            )
          for (const pin of [dp, dm]) {
            if (occupied.has(pin))
              issue(
                'usb-shared',
                prefix + pin + ' has two simultaneous USB assignments.',
              )
            occupied.add(pin)
          }
          use(dp, route.id, 'D+', !port.component)
          use(dm, route.id, 'D−', !port.component)
        }
        if (!plan.requiredModes.includes(m.id)) continue
        fixed.push(
          prefix + route.id + ' ' + port.role + ' · ' + routeName(route),
        )
        if (route.controller === 'pio')
          deferred.push(
            prefix + route.id + ' USB PIO program, state machines and timing',
          )
      }
    }
    if (ports.length)
      deferred.push(
        processor +
          ' · Check USB drivers, bandwidth, power and recovery for each required mode.',
      )
  }
  return plans
}
