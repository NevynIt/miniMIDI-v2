// Compute A0 has one stack address. Its on-board wiring is fixed, separate
// from the editable Base connections and the firmware's eventual slot plan.

export function computePlan(d, board, cpus, placement, review) {
  const pads = (ref) => Object.fromEntries(board?.parts[ref]?.[3] ?? [])
  const coordinator = cpus.find((c) => c.ref === 'U1')
  const debug = [],
    tdm = []
  const receiver = ['GP2', 'GP3', 'GP4', 'GP5']
  const clock = ['GP14', 'GP15']
  const lines = receiver.map(
    (_, n) =>
      !placement.instance &&
      d.connections.find(
        (c) =>
          c.component === placement.id + '-D' + n &&
          c.port === 'audio' &&
          d.buses.some((b) => b.id === c.bus && b.type === 'tdm'),
      ),
  )
  function assign(row, user) {
    row.users.push(user)
    if (row.state !== 'review')
      row.state = row.users.length > 1 ? 'shared' : 'assigned'
  }
  for (const cpu of cpus) {
    const n = Number(cpu.ref.slice(1)) - 1
    const pins = pads(cpu.ref)
    for (const [i, pin] of [...receiver, ...clock].entries()) {
      const row = cpu.gpio.find((g) => g.pin === pin)
      const signal = i < 4 ? 'data' : i === 4 ? 'bclk' : 'fs'
      const via = 'R' + (1000 + n * 100 + (i < 4 ? 10 + i : 50 + i - 4))
      const contact = ['5', '6', '8', '9', '2', '4'][i]
      const net = i < 4 ? 'MCU_D' + i : signal.toUpperCase()
      const resistor = pads(via)
      if (
        !row ||
        !pins[row.pad] ||
        pads('J100')[contact] !== net ||
        resistor[1] !== net ||
        pins[row.pad] !== resistor[2] ||
        row.net !== pins[row.pad]
      ) {
        review.push(cpu.id + ' ' + pin + ' · Check the TDM path through ' + via)
        continue
      }
      const connections = (i < 4 ? [lines[i]] : lines)
        .filter(Boolean)
        .map((c) => c.id)
      tdm.push({
        cpu: cpu.id,
        pin,
        signal,
        via,
        header: 'J100.' + contact,
        net,
        connections,
      })
      for (const connection of connections)
        assign(row, { connection, signal, via })
    }
    if (!n) continue
    for (const [signal, gp, pad, via] of [
      ['SWCLK', 16, '24', 'LINK_SWCLK_' + n],
      ['SWDIO', 16 + n, '25', 'R_SWDIO_' + n],
      ['RUN', 19 + n, '26', 'Q_RUN_' + n],
    ]) {
      const row = coordinator.gpio.find((g) => g.pin === 'GP' + gp)
      const branch = pads(via)
      const reset = signal === 'RUN'
      if (
        !row ||
        !pins[pad] ||
        !branch[1] ||
        pads('U1')[row.pad] !== branch[1] ||
        (reset && branch[2] !== 'GND') ||
        pins[pad] !== branch[reset ? 3 : 2]
      ) {
        review.push(cpu.id + ' · Check the ' + signal + ' path through ' + via)
        continue
      }
      // The target pads belong to the dedicated debug and reset interface.
      // They are not GP24, GP25 or GP26.
      const id = cpu.id + '.' + signal
      debug.push({
        id,
        signal,
        via,
        bidirectional: signal === 'SWDIO',
        from: {
          cpu: coordinator.id,
          ref: 'U1',
          pin: row.pin,
          pad: row.pad,
          net: row.net,
        },
        to: { cpu: cpu.id, ref: cpu.ref, pad, net: pins[pad] },
      })
      assign(row, { service: id, signal, via, target: cpu.ref + '.' + pad })
    }
  }
  return {
    workers: cpus.map((cpu) => cpu.ref),
    receiver,
    clock,
    bootCoordinator: coordinator.ref,
    debug,
    tdm,
  }
}

export function assignmentText(user) {
  const label = user.service
    ? user.signal + ' · ' + user.target
    : user.connection + ' ' + user.signal.toUpperCase()
  return user.via ? label + ' via ' + user.via : label
}
