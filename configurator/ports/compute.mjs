import { position } from '../bus-view.mjs'

// A0 has one discovery address per board. Its four processors share the
// clock pair and all four data lines. Lane components describe contacts.
export function computeBoards(d, h) {
  const boards = []
  for (const p of h.positions.filter((p) => p.type === 'compute')) {
    const cpus = h.processors.filter((cpu) => cpu.board === p.id)
    const plan = h.services.find(
      (s) => s.board === p.id && s.kind === 'compute',
    )
    if (!cpus.length || !plan) continue
    const lanes = new Map()
    for (let n = 0; n < plan.receiver.length; n++) {
      if (p.instance) continue
      const c = d.connections.find(
        (c) => c.component === p.id + '-D' + n && c.port === 'audio',
      )
      if (c)
        lanes.set(c.component, {
          n,
          c,
          bus: d.buses.find((b) => b.id === c.bus),
        })
    }
    boards.push({
      id: p.id,
      label: position(p.instance ?? p.id),
      host: cpus[0].host,
      cpus,
      plan,
      lanes,
    })
  }
  return boards
}

export function addWorkers(board, from, mode, rank, add, link, only = '') {
  const { cpus, plan, label } = board
  const lines = [...board.lanes.values()].filter((l) => l.bus?.type === 'tdm')
  const clocks = new Map()
  for (const l of lines) {
    const pin = l.c.pins
    const key = [l.bus.controller, pin.bclk, pin.fs].join('.')
    if (!clocks.has(key)) clocks.set(key, [])
    clocks.get(key).push(l)
  }
  for (const [i, cpu] of cpus.entries()) {
    if (only && only !== cpu.id) continue
    const title = label + ' · ' + cpu.ref + ' · ' + cpu.platform
    const to = add(
      'cpu:' + cpu.id,
      rank,
      title,
      'N' +
        i +
        ' · ' +
        (cpu.ref === plan.bootCoordinator ? 'Boot + DSP' : 'DSP worker'),
      'tdm',
      { cpu: cpu.id },
    )
    function connect(bundle, signals, kind) {
      const host = bundle[0].bus.controller
      const clock = kind === 'clock'
      const names = signals.map((s) => s.name).join(' / ')
      const pins = signals.map((s) => s.local).join(' / ')
      const upstream = signals.map((s) => s.remote || '—').join(' / ')
      const desc =
        title +
        ' · ' +
        names +
        ' · ' +
        host +
        ' ' +
        upstream +
        ' ↔ ' +
        pins +
        ' · ' +
        signals
          .map(
            (s) =>
              plan.tdm.find(
                (path) => path.cpu === cpu.id && path.pin === s.local,
              )?.via,
          )
          .filter(Boolean)
          .join(' / ')
      const net = host + '.' + upstream + '.' + names
      const range = (s) =>
        signals.length === 4
          ? s.split(' / ')[0] + '–' + s.split(' / ').at(-1)
          : s
      const pinLabel = signals.length === 1 ? ' ' + names : ''
      const source = rank === 1 ? range(upstream) + pinLabel : range(names)
      link(
        from,
        to,
        source,
        range(pins) + pinLabel,
        mode === 'overview'
          ? clock
            ? 'Clock · BCLK / FS'
            : signals.length === 4
              ? 'Shared D0–D3'
              : names
          : names,
        kind,
        desc,
        {
          host,
          pin: signals[0].remote,
          net,
          dir: clock ? 1 : 2,
          refs: bundle.map((l) => l.c.id),
          s: signals.length === 1 ? signals[0].key : undefined,
          missing: signals.some(
            (s) =>
              !s.remote ||
              !plan.tdm.some(
                (path) => path.cpu === cpu.id && path.pin === s.local,
              ) ||
              !cpu.gpio.some(
                (g) => g.pin === s.local && g.net === 'N' + i + '_' + s.net,
              ),
          ),
        },
      )
    }
    for (const bundle of clocks.values()) {
      const clock = ['bclk', 'fs'].map((key, j) => ({
        key,
        name: key.toUpperCase(),
        net: key.toUpperCase(),
        local: plan.clock[j],
        remote: bundle[0].c.pins[key],
      }))
      const data = bundle.map(({ n, c }) => ({
        key: 'data',
        name: 'D' + n,
        net: 'TDMD' + n,
        local: plan.receiver[n],
        remote: c.pins.data,
      }))
      if (mode === 'overview') {
        connect(bundle, clock, 'clock')
        // Only combine a complete, contiguous set. Edits can split a bus.
        if (
          bundle.length === 4 &&
          data.every(
            (s, j) =>
              s.remote === 'GP' + (Number(data[0].remote?.slice(2)) + j),
          )
        ) {
          connect(bundle, data, 'tdm')
        } else data.forEach((s, j) => connect([bundle[j]], [s], 'tdm'))
      } else {
        clock.forEach((s) => connect(bundle, [s], 'clock'))
        data.forEach((s, j) => connect([bundle[j]], [s], 'tdm'))
      }
    }
  }
}

// Identical net names on two stacked boards are independent local signals.
export function addDebug(board, add, link, only = '', selected = '') {
  function processor(end, coordinator) {
    const title = board.label + ' · ' + end.ref + ' · RP2350A'
    const primary = selected ? selected === end.cpu : coordinator
    return add(
      'cpu:' + end.cpu,
      primary ? 0 : 1,
      title,
      coordinator ? 'SWD controller' : 'SWD target',
      'swdio',
      { cpu: end.cpu, primary },
    )
  }
  for (const { signal, via, bidirectional, from, to } of board.plan.debug) {
    if (only && only !== to.cpu) continue
    const a = processor(from, true),
      b = processor(to, false)
    const source = from.pin + ' ' + (signal === 'RUN' ? 'RESET' : signal)
    const target = signal + ' · P' + to.pad
    const details = [
      board.label +
        ' · ' +
        from.ref +
        ' ' +
        from.pin +
        ' (pad ' +
        from.pad +
        ')',
      from.net,
      via,
      to.net,
      to.ref + ' ' + signal + ' (pad ' + to.pad + ')',
    ].join(bidirectional ? ' ↔ ' : ' → ')
    link(a, b, source, target, via, signal.toLowerCase(), details, {
      pin: from.pin,
      host: from.cpu,
      net: from.cpu + '.' + from.net,
      dir: bidirectional ? 2 : 1,
    })
  }
}
