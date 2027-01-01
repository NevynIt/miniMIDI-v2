// Check the stock profiles against the embedded board, including both halves
// of each differential pair. Only follow the fitted data resistors and the
// TS3USB30E DGS contacts in the selected position (TI tables 4-1 and 7-1).
export function usbPCB(type, parts, gpio, plan) {
  const processing = type === 'processing'
  const service = type === 'cv' || type === 'trs'
  const wireless = type === 'wireless'
  const base = type === 'base' || type === 'baseTwo'
  if (!(processing || service || wireless || base || type === 'compact'))
    return []
  if (!parts || !plan) return ['Missing USB profile or PCB data']
  const errors = new Set()
  const check = (ok, msg) => {
    if (!ok) errors.add(msg)
  }
  const pad = (ref, n) => parts[ref]?.[3].find(([k]) => k === String(n))?.[1]
  const gpioNet = (pin) => gpio.find((row) => row.pin === pin)?.net
  const fitted = (ref) => parts[ref] && !parts[ref][2]
  const { ports, selector } = plan
  const expected = service ? ['J7'] : processing || base ? ['J1', 'J2'] : ['J1']
  check(
    ports.length === expected.length &&
      expected.every((id) => ports.some((p) => p.id === id)),
    'USB connectors differ from the PCB',
  )
  check(!!selector === processing, 'Check the USB selector on this PCB')
  if (processing) {
    check(
      selector?.id === 'JP2' &&
        selector.pin === 'GP22' &&
        selector.net === 'USB_MODE' &&
        selector.default === 'low' &&
        selector.switches.join(',') === 'U7,U10' &&
        gpioNet(selector.pin) === selector.net &&
        pad('JP2', 2) === selector.net &&
        pad('JP2', 1) === 'GND' &&
        pad('JP2', 3) === '+3V3' &&
        fitted('R20') &&
        pad('R20', 1) === selector.net &&
        pad('R20', 2) === 'GND',
      'Check JP2, USB_MODE and the pull-down on GP22',
    )
    for (const ref of ['U7', 'U10'])
      check(
        fitted(ref) &&
          parts[ref][0].startsWith('TS3USB30EDGS') &&
          pad(ref, 1) === 'USB_MODE' &&
          pad(ref, 9) === 'GND',
        'Check ' + ref + ' select and enable',
      )
  }
  for (const p of ports) {
    const host = p.id === 'J2'
    check(
      fitted(p.id) &&
        p.role === (host ? 'host' : 'device') &&
        pad(p.id, service ? 1 : 'A4') ===
          (host
            ? 'HOST_VBUS'
            : service || wireless
              ? 'USB_VBUS'
              : 'USB_C_VBUS'),
      'Check ' + p.id + ' role and VBUS',
    )
    if (!host && !wireless)
      check(
        gpioNet(p.sense) === (service ? 'USB_VBUS_VALID' : 'USB_VBUS_DET'),
        'Check ' + p.id + ' VBUS sense',
      )
  }
  for (const m of plan.modes) {
    const joins = new Map()
    function connect(a, b, via) {
      if (!a || !b) return
      for (const [from, to] of [
        [a, b],
        [b, a],
      ]) {
        if (!joins.has(from)) joins.set(from, [])
        joins.get(from).push({ to, via })
      }
    }
    const resistors = wireless ? ['R2', 'R3'] : ['R18', 'R19', 'R29', 'R30']
    for (const ref of resistors) {
      if (fitted(ref) && /^(22|27)R/.test(parts[ref][0]))
        connect(pad(ref, 1), pad(ref, 2))
    }
    if (processing)
      for (const ref of ['U7', 'U10']) {
        connect(pad(ref, 4), pad(ref, m.id === 'high' ? 3 : 2), ref)
        connect(pad(ref, 6), pad(ref, m.id === 'high' ? 7 : 8), ref)
      }
    function follow(from, to) {
      if (!from || !to) return
      const paths = new Map([[from, []]])
      for (const [net, path] of paths) {
        if (net === to) return path
        for (const edge of joins.get(net) ?? [])
          if (!paths.has(edge.to))
            paths.set(edge.to, edge.via ? [...path, edge.via] : path)
      }
    }
    for (const path of m.paths) {
      for (const dp of [true, false]) {
        const pin = path.pins?.[dp ? 'dp' : 'dm']
        const native = pad('U1', wireless ? (dp ? 14 : 13) : dp ? 52 : 51)
        const pio = processing || base ? gpioNet(dp ? 'GP4' : 'GP5') : null
        const offline = path.controller === 'disconnected'
        const source = path.controller === 'pio' ? pio : native
        const target = pad(path.id, service ? (dp ? 4 : 3) : dp ? 'A6' : 'A7')
        const err =
          m.id +
          ' · ' +
          path.id +
          ' ' +
          (dp ? 'D+' : 'D−') +
          ' disagrees with PCB routing'
        check(
          target && (service || target === pad(path.id, dp ? 'B6' : 'B7')),
          err,
        )
        if (offline) check(!follow(native, target) && !follow(pio, target), err)
        else {
          check(
            follow(source, target)?.join(',') === (path.via ?? []).join(','),
            err,
          )
          if (pin || wireless || path.controller === 'pio')
            check(pin && gpioNet(pin) === source, err)
        }
      }
    }
  }
  return [...errors]
}
