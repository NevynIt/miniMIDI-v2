// The same editable endpoints feed both projections. Fold *after* following switch paths.
import { usbCircuit, usbTerminals } from './usb-graph.mjs'
import { assignmentText } from '../model/compute.mjs'
import { netIndex } from '../model/hardware.mjs'
import { computeBoards, addWorkers, addDebug } from './compute.mjs'
import {
  busPath,
  upstream,
  position as compact,
  hex as address,
} from '../bus-view.mjs'

export const palette = {
  spi: '#ab4d17',
  sdio: '#ab4d17',
  tdm: '#215faa',
  i2s: '#137865',
  codec: '#007966',
  clock: '#7853bb',
  swclk: '#7150b3',
  swdio: '#12639c',
  run: '#a04422',
  i2c: '#007993',
  gpio: '#b03765',
  pcb: '#496a81',
  power: '#a1432e',
  unknown: '#7a5967',
  memory: '#674895',
  usb: '#315c99',
  switch: '#906123',
  inactive: '#6e7885',
}
export const labels = {
  spi: 'SPI',
  sdio: 'SDIO',
  tdm: 'MCU data',
  i2s: 'I²S',
  codec: 'Codec',
  clock: 'Clock',
  swclk: 'SWD clock',
  swdio: 'SWD data',
  run: 'Reset',
  i2c: 'I²C',
  gpio: 'Control',
  pcb: 'PCB net',
  power: 'Supply',
  unknown: 'Unresolved',
  memory: 'QSPI',
  usb: 'USB data',
  switch: 'Selector',
  inactive: 'Disconnected',
}
const short = {
  codec: 'Audio codec',
  storage: 'microSD',
  sd: 'microSD',
  ui: 'Buttons',
  pixel: 'LED pixels',
  oled: 'OLED',
  mux: 'I²C switch',
  rootMux: 'Bay switch',
  eeprom: 'EEPROM',
  base: 'Base',
  baseTwo: 'Base',
  compact: 'Compact Base',
  processing: 'Processing',
  wireless: 'Wireless',
  trs: 'TRS MIDI',
  led: 'LED',
  cv: 'CV & gate',
  compute: 'Compute',
}
const sdPads = { sck: 'P5 CLK', cs: 'P2 DAT3', mosi: 'P3 CMD', miso: 'P7 DAT0' }
const codecPads = {
  bclk: 'P2 BCLK',
  fs: 'P3 FS',
  din: 'P4 DIN',
  dout: 'P5 DOUT',
  scl: 'P8 SCL',
  sda: 'P9 SDA',
}
const signalNames = {
  sda: 'SDA',
  scl: 'SCL',
  sck: 'SCK',
  cs: 'CS',
  mosi: 'MOSI',
  miso: 'MISO',
  bclk: 'BCLK',
  fs: 'FS',
  din: 'DIN',
  dout: 'DOUT',
}
const titleCase = (s) =>
  s.replace(/miniMIDI /g, '').replace(/ \(discovery only\)/, '')
const networkTag = (net) =>
  /SWCLK/.test(net)
    ? 'swclk'
    : /SWDIO/.test(net)
      ? 'swdio'
      : /RST_REQ|_RUN$/.test(net)
        ? 'run'
        : net === 'USB_MODE'
          ? 'switch'
          : /USB/.test(net)
            ? 'usb'
            : /^(GND|AGND|[+])/.test(net)
              ? 'power'
              : /SDA|SCL/.test(net)
                ? 'i2c'
                : /BCLK|(_|^)FS($|_)/.test(net)
                  ? 'clock'
                  : /TDM|MCU_D/.test(net)
                    ? 'tdm'
                    : /CODEC/.test(net)
                      ? 'codec'
                      : /^SD_/.test(net)
                        ? 'spi'
                        : 'pcb'
const sortSignal = (s) =>
  [
    'data',
    'bclk',
    'fs',
    'din',
    'dout',
    'miso',
    'cs',
    'sck',
    'mosi',
    'sda',
    'scl',
  ].indexOf(s)
export function makeGraph(
  d,
  check,
  view,
  h,
  {
    mode = 'wires',
    layer = 'all',
    target = '',
    focus = '',
    preview,
    chip = '',
    debug = false,
    endpoint: destination = '',
  } = {},
) {
  const blocks = new Map(),
    links = []
  const components = new Map(d.components.map((c) => [c.id, c]))
  const buses = new Map(d.buses.map((b) => [b.id, b]))
  const paths = new Map(d.connections.map((c) => [c.id, c]))
  const collapsed = (id) => (layer === 'bus' ? undefined : view.hidden.get(id))
  const projected = (id) => (collapsed(id) ? 'group:' + collapsed(id).id : id)
  const pName = (id) =>
    check.resolved.get(id)?.name ?? components.get(id)?.profile ?? id
  const definition = (id) => components.get(id)?.profile
  const baseLayer = layer === 'all' || layer === 'signals'
  const byId = new Map(h.processors.map((p) => [p.id, p]))
  const compute = computeBoards(d, h)
  const laneOwner = new Map(
    compute.flatMap((board) =>
      [...board.lanes.keys()].map((id) => [id, board]),
    ),
  )
  const showWorkers = baseLayer || layer === 'audio'
  const tap = (board) => 'tdm:' + board.id
  function add(id, rank, title, sub, kind, extra = {}) {
    if (!blocks.has(id))
      blocks.set(id, { id, rank, title, sub, kind, lines: [], ...extra })
    return id
  }
  function block(id, rank, kind) {
    const g = collapsed(id),
      key = projected(id),
      part = h.bindings[id]
    const profile = definition(id),
      label = Object.hasOwn(short, profile)
        ? short[profile]
        : titleCase(pName(id))
    const tag =
      part?.board && part.board !== 'Base' ? compact(part.board) + ' ' : ''
    const primary =
      id === d.primary || !!(g && view.hidden.get(d.primary) === g)
    if (g) {
      const ids = [...view.hidden]
        .filter(([, owner]) => owner === g)
        .map(([k]) => k)
      const boards = compute.filter((b) => ids.includes(b.host))
      const names = ids
        .filter(
          (id) => !laneOwner.has(id) || !boards.includes(laneOwner.get(id)),
        )
        .map((c) => {
          const title = Object.hasOwn(short, definition(c))
            ? short[definition(c)]
            : titleCase(pName(c))
          const addresses =
            check.resolved
              .get(c)
              ?.ports.map((p) =>
                address(
                  p.address?.fixed ??
                    d.connections.find(
                      (x) => x.component === c && x.port === p.id,
                    )?.address,
                ),
              )
              .filter(Boolean) ?? []
          return title + (addresses.length ? ' ' + addresses.join('/') : '')
        })
      for (const board of boards) {
        names.push(board.cpus.length + ' × RP2350A')
        names.push('SWD · U1 → U2, U3, U4')
      }
      return add(
        key,
        primary ? 1 : rank,
        compact(g.id) + ' · ' + g.name.split(' · ').at(-1),
        names.join(' / '),
        kind,
        {
          group: g.id,
          members: ids,
          primary,
          entries: names,
          cpuIds: boards.flatMap((b) => b.cpus.map((cpu) => cpu.id)),
        },
      )
    }
    const lane = laneOwner.get(id)
    if (lane && showWorkers)
      return add(
        tap(lane),
        2,
        lane.label + ' · Shared TDM',
        'Compute · U1 controls U2–U4',
        'tdm',
        { members: [...lane.lanes.keys()], compute: lane.id },
      )
    const addr =
      layer === 'bus'
        ? check.resolved
            .get(id)
            ?.ports.map((p) =>
              address(
                p.address?.fixed ??
                  d.connections.find(
                    (c) => c.component === id && c.port === p.id,
                  )?.address,
              ),
            )
            .filter(Boolean)
            .join('/')
        : ''
    const sub = [addr, compact(id), byId.get(id)?.platform, part?.parts?.[0]]
      .filter(Boolean)
      .join(' · ')
    return add(id, primary ? 1 : rank, tag + label, sub, kind, {
      members: [id],
      primary,
    })
  }
  function link(a, b, left, right, label, kind, desc, options = {}) {
    if (a === b) return
    const l = { a, b, left, right, label, kind, desc, ...options }
    links.push(l)
  }
  const headerView = layer === 'headers',
    pinView = layer === 'local'
  if (layer === 'compute') {
    const board = compute.find((b) => b.id === target) ?? compute[0]
    if (board && debug) addDebug(board, add, link, chip)
    else if (board) {
      const input = add(
        tap(board),
        0,
        board.label + ' · Compute',
        board.lanes.size ? 'Base pins · shared TDM' : 'No TDM inputs assigned',
        'tdm',
        { primary: true },
      )
      addWorkers(board, input, mode, 1, add, link, chip)
    }
  } else if (layer === 'usb') {
    const cpu =
      h.processors.find((p) => p.id === target) ??
      h.processors.find((p) => p.usb?.ports.length)
    if (cpu?.usb?.ports.length)
      usbCircuit(cpu, preview, mode, compact(cpu.id), add, link)
  } else if (layer === 'services') {
    const cpu = h.processors.find((p) => p.id === target) ?? h.processors[0]
    if (cpu) {
      const site = h.positions.find((p) => p.id === cpu.board),
        name = compact(cpu.board ?? cpu.id)
      const board = h.boards[site?.type]
      const a = add(
        'cpu:' + cpu.id,
        0,
        name + ' · ' + (cpu.ref ?? 'CPU'),
        cpu.platform,
        'i2c',
        { primary: true },
      )
      const local = (group, sub, kind, pin, value, description) => {
        const b = add('service:' + group, 1, group, sub, kind)
        link(
          a,
          b,
          pin,
          value,
          group,
          kind,
          name + ' · ' + pin + ' ↔ ' + value + ' · ' + description,
          { host: cpu.host, pin, net: cpu.id + '.' + pin },
        )
      }
      for (const m of cpu.memory)
        local(
          'Memory',
          'Nominal capacity',
          'memory',
          m.kind === 'flash' ? 'QSPI CS0' : 'GP0 CS1',
          m.device + ' ' + m.kind + ' ' + m.nominalBytes / 1048576 + ' MiB',
          'The chips share QSPI data. Confirm fitted capacity and timing before allocating buffers.',
        )
      const module = compute.find((b) => b.id === site?.id)
      if (module)
        addDebug(
          module,
          add,
          link,
          cpu.id === module.cpus[0].id ? '' : cpu.id,
          cpu.id,
        )
      if (cpu.usb) usbTerminals(cpu.usb, preview, mode, a, 1, name, add, link)
      const groups = new Map([
        [
          'Control',
          [
            'I2C_RESET_N',
            'RESET_RELEASE',
            'ADC_BUS_ARM',
            'MODULE_IRQ_N',
            'IRQ_DRIVE',
            'STACK_POWER_EN',
            'USB_MODE',
            'USB_VBUS_DET',
            'VBUS_VALID',
            'USB_VBUS_VALID',
            'RESET_SENSE',
            'ARM_SENSE',
          ],
        ],
        [
          'Codec taps',
          ['CODEC_TX_IO', 'CODEC_RX_IO', 'CODEC_IN', 'CODEC_OUT', 'CODEC_OE'],
        ],
        ['Local I²C', ['LOCAL_SDA', 'LOCAL_SCL']],
        ['Storage', ['SD_CLK', 'SD_CS_N', 'SD_MISO', 'SD_MOSI', 'SD_CARD_N']],
        [
          'Lane drivers',
          ['TDM_TX2', 'TDM_OE2', 'TDM_TX3', 'TDM_OE3', 'TDM_D0_OUT', 'TDM_OE'],
        ],
      ])
      for (const [group, names] of groups)
        for (const r of cpu.gpio)
          if (names.includes(r.net))
            local(
              group,
              group === 'Storage' ? 'Check J6 and media' : 'Physical nets',
              networkTag(r.net),
              r.pin,
              r.net,
              'Board-level connection. Firmware has to select a driver.',
            )
      if ((!links.length || (module && cpu.ref !== 'U1')) && board)
        for (const r of cpu.gpio.filter(
          (r) => r.net && r.net !== 'NC' && !r.net.startsWith('unconnected-'),
        ))
          local(
            'Processor nets',
            cpu.ref,
            'pcb',
            r.pin,
            r.net,
            'Local pad ' + r.pad,
          )
    }
  } else if (headerView) {
    for (const hop of h.headers.filter((x) => !target || x.to === target)) {
      const board = (id) => h.boards[h.positions.find((p) => p.id === id).type]
      const a = add(
        hop.from + '.' + hop.source,
        0,
        compact(hop.from) + ' · ' + hop.source,
        board(hop.from).name,
        'pcb',
      )
      const b = add(
        hop.to + '.' + hop.target,
        1,
        compact(hop.to) + ' · ' + hop.target,
        board(hop.to).name,
        'i2c',
      )
      for (const [n, src, dst] of hop.pins) {
        const clean = (v) =>
          !v ? 'Unknown' : v.startsWith('unconnected-') ? 'NC' : v
        link(
          a,
          b,
          n + '  ' + clean(src),
          n + '  ' + clean(dst),
          'Pin ' + n,
          networkTag(src),
          a + '.' + n + '  ' + src + '  ↔  ' + b + '.' + n + '  ' + dst,
          { net: a + '.' + n },
        )
      }
    }
  } else if (pinView) {
    const cpu = h.processors.find((p) => p.id === target) ?? h.processors[0]
    if (cpu) {
      const pcb = h.boards[h.positions.find((p) => p.id === cpu.board)?.type],
        nets = netIndex(pcb?.parts ?? {})
      const a = add(
        'local:' + cpu.id,
        0,
        compact(cpu.id),
        cpu.platform + ' · ' + (cpu.ref ?? 'header'),
        'i2c',
        { primary: true },
      )
      for (const row of cpu.gpio) {
        const ends = (nets.get(row.net) ?? []).filter(
          (pair) => pair !== cpu.ref + '.' + row.pad,
        )
        const assignments = row.users.map(assignmentText)
        const net = row.net?.startsWith('unconnected-') ? 'NC' : row.net
        const destination =
          ends.join('  ·  ') || assignments.join('  ·  ') || row.state
        const band = Math.floor(cpu.gpio.indexOf(row) / 10)
        const b = add(
          'bank:' + cpu.id + ':' + band,
          1,
          'PCB contacts ' + (band + 1),
          pcb?.name ?? 'Declared routes',
          'pcb',
        )
        link(
          a,
          b,
          row.pin + (row.pad ? '   P' + row.pad : ''),
          destination,
          net ?? row.state,
          networkTag(net),
          [
            cpu.id + ' ' + row.pin,
            row.pad ? 'pad ' + row.pad : '',
            row.net,
            destination,
            ...assignments,
          ]
            .filter(Boolean)
            .join(' · '),
          {
            net: cpu.id + '.' + row.pin,
            host: cpu.host,
            pin: row.pin,
            ghost: !ends.length && !assignments.length,
          },
        )
      }
    }
  } else {
    // Keep the immediate upstream switch in mixed views too.
    const tracing = layer === 'bus'
    const traced = tracing ? buses.get(target) : null
    const chain = traced ? upstream(d, traced) : null
    const focusedCompute = compute.find(
      (b) => b.host === focus || b.lanes.has(focus),
    )
    function depth(b, seen = new Set()) {
      if (!b?.via || seen.has(b.id)) return 0
      seen.add(b.id)
      return 1 + depth(buses.get(paths.get(b.via.connection)?.bus), seen)
    }
    const visiblePorts = new Set()
    const upstreamLinks = new Set(chain?.steps.map((s) => s.connection))
    if (focus)
      for (const link of d.connections.filter((c) => c.component === focus)) {
        let bus = buses.get(link.bus)
        while (bus?.via && !upstreamLinks.has(bus.via.connection)) {
          upstreamLinks.add(bus.via.connection)
          bus = buses.get(paths.get(bus.via.connection)?.bus)
        }
      }
    function endpoint(c) {
      const bus = buses.get(c.bus),
        host = bus?.controller ?? 'missing:' + c.bus
      const via = bus?.via,
        upstream = paths.get(via?.connection)
      const allI2C = bus?.type === 'i2c'
      const effective =
        allI2C && via
          ? (upstream?.component ?? 'Missing switch ' + via.connection)
          : host
      if (
        tracing &&
        !upstreamLinks.has(c.id) &&
        (c.bus !== target || (destination && c.id !== destination))
      )
        return
      const protocol = bus?.type ?? 'unknown',
        owner = definition(c.component)
      const port = check.resolved
        .get(c.component)
        ?.ports.find((p) => p.id === c.port)
      const addr = address(port?.address?.fixed ?? c.address)
      if (
        !baseLayer &&
        !tracing &&
        layer !== protocol &&
        !(layer === 'audio' && ['tdm', 'i2s'].includes(protocol)) &&
        !(layer === 'storage' && ['spi', 'sdio'].includes(protocol))
      )
        return
      if (layer === 'signals' && via && d.stack && !focus) return
      if (
        focus &&
        ![host, effective, c.component].includes(focus) &&
        !upstreamLinks.has(c.id) &&
        !focusedCompute?.lanes.has(c.component)
      )
        return
      const branch = via ? busPath(d, bus) : ''
      let aRank = host === d.primary ? 1 : 2
      let bRank =
        host === d.primary && ['spi', 'sdio', 'i2c'].includes(protocol) && !via
          ? 0
          : aRank + 1
      if (allI2C) {
        aRank = depth(bus) + 1
        bRank = aRank + 1
      }
      const kind = owner === 'codec' && protocol === 'tdm' ? 'codec' : protocol
      const a = block(effective, aRank, kind)
      let b = block(c.component, bRank, kind)
      // When both endpoints are inside a folded board, keep the internal device visible as a terminal.
      if (a === b) {
        b = add(
          'inside:' + c.component,
          bRank,
          owner === 'sd'
            ? 'microSD · J6'
            : c.port === 'descriptor'
              ? compact(h.bindings[c.component]?.board ?? c.component) +
                ' EEPROM'
              : compact(c.component),
          compact(collapsed(c.component)?.id ?? c.component) +
            ' · ' +
            pName(c.component),
          kind,
          { members: [c.component], inner: true },
        )
        if (blocks.get(b).rank === blocks.get(a).rank) blocks.get(b).rank++
      }
      visiblePorts.add(c.component + '.' + c.port)
      const names = port?.signals ?? (protocol === 'i2c' ? ['sda', 'scl'] : [])
      const signals = [
        ...new Set([
          ...names,
          ...Object.keys(c.pins),
          ...Object.keys(c.peerPins ?? {}),
        ]),
      ].sort((a, b) => sortSignal(a) - sortSignal(b))
      const context = [
        c.bus,
        branch,
        effective + ' → ' + c.component + '.' + c.port,
        addr,
        pName(c.component),
      ]
        .filter(Boolean)
        .join(' · ')
      const connected = signals.map((s) => [
        s,
        c.pins[s] || '—',
        c.peerPins?.[s],
      ])
      const prefix = collapsed(c.component)
        ? ({
            processing: '',
            wireless: '',
            cv: '',
            trs: '',
            led: '',
            mux: '',
            eeprom: 'ID',
            codec: 'U1',
            ui: 'Keys',
            oled: 'OLED',
          }[owner] ?? compact(c.component)) + ' '
        : ''
      const lane = laneOwner.get(c.component)?.lanes.get(c.component)
      const laneName = lane ? 'D' + lane.n : ''
      if (mode === 'overview' || !signals.length) {
        const title =
          protocol === 'tdm' && c.port.startsWith('lane')
            ? 'MCU D' + c.port.slice(4)
            : (labels[kind] ?? protocol)
        const pins = connected
          .map(([, pin]) => pin.replace(/^GP/, ''))
          .join('/')
        const left =
          allI2C && via
            ? 'Channel ' + via.channel
            : pins && connected.every(([, p]) => /^GP/.test(p))
              ? 'GP' + pins
              : pins || 'Pending'
        const right = prefix + (addr || c.port)
        const label =
          protocol === 'i2c' && via
            ? 'I²C · ch ' + via.channel
            : protocol === 'spi'
              ? 'Read / write SPI'
              : protocol === 'gpio'
                ? 'Pixel data'
                : title + ' · ' + compact(c.bus)
        if (protocol === 'tdm' && c.pins.bclk && c.pins.fs) {
          const peer = c.peerPins
          const clock = peer ? peer.bclk + ' / ' + peer.fs : 'BCLK / FS'
          const clockPins = c.pins.bclk + ' / ' + c.pins.fs
          link(
            a,
            b,
            clockPins,
            clock,
            'Drive BCLK & FS',
            'clock',
            context + ' · ' + clockPins + ' → ' + clock,
            { c, host, net: host + '.' + clockPins, dir: 1 },
          )
          for (const [s, pin, to] of connected.filter(
            ([s]) => !['bclk', 'fs'].includes(s),
          )) {
            const audio = s === 'din' || s === 'dout'
            link(
              a,
              b,
              pin,
              to ?? (laneName || s.toUpperCase()),
              s === 'din' ? 'Playback' : s === 'dout' ? 'Capture' : title,
              kind,
              context +
                ' · ' +
                pin +
                ' ↔ ' +
                (to ?? (laneName || s.toUpperCase())),
              {
                c,
                host,
                s,
                net: c.id + '.' + s,
                dir: audio ? (s === 'din' ? 1 : -1) : 2,
              },
            )
          }
          return
        }
        link(
          a,
          b,
          left,
          right,
          label,
          kind,
          context +
            ' · ' +
            connected
              .map(
                ([s, p, q]) => s.toUpperCase() + ' ' + p + (q ? ' → ' + q : ''),
              )
              .join(' · '),
          {
            c,
            host,
            net: c.id,
            dir: protocol === 'gpio' ? 1 : 2,
            missing:
              !signals.length || connected.some(([, pin]) => pin === '—'),
          },
        )
      } else
        for (const [s, pin, peer] of connected) {
          const name =
            s === 'data' && (laneName || c.port.startsWith('lane'))
              ? laneName || 'D' + c.port.slice(4)
              : (signalNames[s] ?? s.toUpperCase())
          const remote =
            owner === 'pixel'
              ? 'JP111 DATA'
              : peer
                ? peer + ' ' + name
                : owner === 'sd' && sdPads[s]
                  ? sdPads[s]
                  : owner === 'codec' && codecPads[s] && protocol !== 'i2c'
                    ? codecPads[s]
                    : name
          const color = ['bclk', 'fs', 'lrclk'].includes(s) ? 'clock' : kind
          const from =
            allI2C && via
              ? 'CH' + via.channel + ' ' + name
              : pin +
                '  ' +
                (owner === 'codec' && s === 'din'
                  ? 'OUT'
                  : owner === 'codec' && s === 'dout'
                    ? 'IN'
                    : name)
          const to = (
            (protocol === 'i2c' ? prefix + addr + '  ' : '') + remote
          ).trim()
          const label = protocol === 'tdm' ? name : compact(c.bus)
          const desc =
            context +
            ' · ' +
            host +
            ' ' +
            pin +
            ' ' +
            name +
            ' ↔ ' +
            c.component +
            ' ' +
            remote
          const key =
            protocol === 'i2c' ? c.bus + '.' + s : host + '.' + pin + '.' + s
          link(a, b, from, to, label, color, desc, {
            host,
            pin,
            c,
            s,
            net: key,
            missing: pin === '—' || (port?.role === 'peer' && !peer),
          })
        }
    }
    for (const c of d.connections) endpoint(c)

    const routed = new Set()
    if (baseLayer)
      for (const cpu of h.processors) {
        const plan = cpu.usb
        if (
          !plan?.ports.length ||
          (focus &&
            focus !== cpu.id &&
            !plan.ports.some((p) => p.component === focus))
        )
          continue
        const a = block(cpu.host, cpu.host === d.primary ? 1 : 2, 'usb')
        const rank = blocks.get(a).rank
        usbTerminals(
          plan,
          preview,
          mode,
          a,
          cpu.host === d.primary ? rank - 1 : rank + 1,
          compact(cpu.board ?? cpu.host),
          add,
          link,
          focus,
        )
        for (const p of plan.ports) if (p.component) routed.add(p.component)
      }
    if (baseLayer || layer === 'audio') {
      // Physical support circuits come from the selected board. Keep them separate from user wiring.
      for (const placement of h.positions) {
        const id = placement.id,
          part = placement.type
        const local = (s) => id + '-' + s
        const base = () => block(d.primary, 1, 'gpio')
        if (
          part === 'codec' &&
          components.has(local('codec')) &&
          (!focus || [local('codec'), d.primary].includes(focus))
        ) {
          const a = block(local('codec'), 2, 'codec')
          const b = add(
            'jacks:' + id,
            3,
            compact(id) + ' · Audio jacks',
            'Analog stages',
            'codec',
          )
          for (const [n, name] of [
            'Input 1',
            'Input 2',
            'Line out 1',
            'Line out 2',
          ].entries())
            link(
              a,
              b,
              name,
              'J' + (n + 2),
              n < 2 ? 'Capture' : 'Playback',
              'codec',
              compact(id) +
                ' · ' +
                name +
                ' through the analog stage at J' +
                (n + 2),
              { dir: n < 2 ? -1 : 1, net: id + '.J' + (n + 2) },
            )
          link(
            base(),
            a,
            'GP9 ARM',
            'U7.3 ARM',
            'ADC bus arm',
            'gpio',
            'Base GP9 enables the codec return through U7 and U6. Firmware must schedule the driver.',
            { host: d.primary, pin: 'GP9', net: 'main.GP9', dir: 1 },
          )
        }
        if (
          part === 'ui' &&
          baseLayer &&
          components.has(local('keys')) &&
          (!focus || [local('keys'), d.primary].includes(focus))
        ) {
          const a = block(local('keys'), layer === 'signals' ? 0 : 2, 'gpio')
          link(
            base(),
            a,
            'GP12 IRQ',
            'U110 IRQ',
            'Shared IRQ',
            'gpio',
            'UI expander interrupt to the Base. Check the source over I²C.',
            { host: d.primary, pin: 'GP12', net: 'main.GP12', dir: -1 },
          )
        }
      }
    }
    if (layer === 'all' && !focus)
      for (const p of h.positions.filter((p) => p.type === 'spacer')) {
        add(
          'spacer:' + p.id,
          2,
          compact(p.id) + ' · Spacer',
          'Pass-through · no I²C address',
          'pcb',
          { lines: ['28 contacts · see Stack headers'] },
        )
      }
    if (layer === 'all' && !focus)
      for (const c of d.components) {
        if (routed.has(c.id)) continue
        const key = block(c.id, c.id === d.primary ? 1 : 2, 'pcb')
        for (const port of check.resolved.get(c.id)?.ports ?? [])
          if (
            port.role !== 'controller' &&
            !visiblePorts.has(c.id + '.' + port.id)
          )
            blocks
              .get(key)
              .lines.push(compact(c.id) + '.' + port.id + ' · open')
      }
    if (showWorkers)
      for (const board of compute) {
        const key = tap(board)
        if (blocks.has(key)) addWorkers(board, key, mode, 3, add, link)
        else if (!board.lanes.size && blocks.has(board.host)) {
          blocks.get(board.host).lines.push('4 × RP2350A', 'U1 · U2 · U3 · U4')
          blocks.get(board.host).compute = board.id
        }
      }
  }
  // Multiple TDM lane records describe one pair of clock wires at each peer.
  // Keep the connection IDs and descriptions on the trace even when they share a stroke.
  const unique = new Map()
  for (const l of links) {
    const board = l.c && collapsed(l.c.component)
    const owner = board && h.positions.find((p) => p.id === board.id)
    // Each stacked module has one upstream SDA/SCL pair. Fold only the path behind
    // that exact switch, retaining all destinations for selection and checking.
    const wire = paths.get(buses.get(l.c?.bus)?.via?.connection)
    const via = wire && collapsed(wire.component) === board ? wire : l.c
    const throughSwitch =
      layer === 'all' &&
      l.kind === 'i2c' &&
      owner &&
      via?.port === 'switch' &&
      via.pins.sda === l.c.pins.sda &&
      via.pins.scl === l.c.pins.scl
    const key = throughSwitch
      ? [l.a, l.b, via.id, l.s].join('|')
      : l.c && l.kind === 'clock'
        ? [
            l.a,
            l.b,
            l.net,
            laneOwner.get(l.c.component)?.id ?? l.c.component,
            l.right,
          ].join('|')
        : unique.size
    const prior = unique.get(key)
    if (prior) {
      prior.refs.push(l.c.id)
      prior.desc += ' · ' + l.desc
    } else {
      l.refs ??= l.c ? [l.c.id] : []
      unique.set(key, l)
    }
  }
  const lines = [...unique.values()]

  return { blocks: [...blocks.values()], links: lines }
}
