// Adapt the Standard APC simulator over its published MIDI and lamp protocol.
// The panel, register assignments, routing, slots and synthesis all run inside
// the unmodified Firmware Designer APC project.
import { simulator } from './io.js'
import { batch } from './panel.js'
const address = (i) => (4 - (i >> 3)) * 8 + (i % 8)
export async function makeInstrument(bin) {
  const player = await simulator(bin)
  let packet = player.tick([]),
    events = [],
    binding
  const pending = new Map()
  const frame = () => packet.slice(8, 136)
  function tick() {
    packet = player.tick(events)
    events = []
    return new Int16Array(packet.buffer, packet.byteOffset + 392, 512)
  }
  function send(cable, status, n, v) {
    events.push(cable, status, n, v)
  }
  function tap(n) {
    send(1, 144, n, 127)
    send(1, 128, n, 0)
  }
  function pad(i) {
    tap(address(i))
  }
  function select(index) {
    tap(64)
    tap(index >= 8 ? 71 : 70)
    pad(index % 8)
  }
  function configure(programs, strict, tempo) {
    const key = JSON.stringify([programs, strict])
    if (key === binding) return
    binding = key
    quiet()
    // Start with the generated project's normal preset. Use Assign, then
    // Play A just as the controller does, including the two sound banks.
    tap(64)
    if (frame()[41]) tap(85)
    for (const [index, list] of [
      [0, programs],
      [1, [15]],
      [9, [28]],
    ]) {
      select(index)
      tick()
      const m = frame()
      for (let j = 0; j < 16; j++) if (m[94 + (j >> 3)] & (1 << (j & 7))) pad(j + 8)
      tap(65)
      list.slice(0, 16).forEach((program, i) => {
        pad(32 + (program >> 5))
        pad(8 + i)
        pad(program % 32)
      })
      tap(64)
      list.slice(0, 16).forEach((_, i) => pad(8 + i))
      pad(27)
      tick()
    }
    // The three existing song parts use the first three external MIDI inputs.
    tap(67)
    for (const [input, index] of [
      [1, 0],
      [2, 1],
      [3, 9],
    ]) {
      pad(input)
      tick()
      if (!(frame()[address(8 + index)] & 128)) pad(8 + index)
    }
    select(0)
    tick()
    setTempo(tempo)
  }
  function setTempo(tempo) {
    const m = frame(),
      bpm = m[53] + 256 * m[54]
    if (tempo === bpm) return
    if (m[40] !== 2) tap(66)
    let delta = tempo - bpm
    while (delta) {
      const x = Math.sign(delta) * Math.min(63, Math.abs(delta))
      send(1, 176, 55, (128 + x) % 128)
      delta -= x
    }
    if (m[40] !== 2) {
      if (m[40] === 6) {
        tap(98)
        pad(6)
      } else tap(64 + m[40])
    }
    tick()
  }
  function note(cable, n, v) {
    const id = cable * 128 + n
    const count = pending.get(id) || 0
    if (v) pending.set(id, count + 1)
    else if (count > 1) {
      pending.set(id, count - 1)
      return
    } else pending.delete(id)
    send(cable, v ? 144 : 128, n, v)
  }
  function quiet() {
    events = []
    pending.clear()
    tap(81)
    tick()
  }
  function input(part, n, v, live) {
    const cable = live ? 0 : part === 9 ? 4 : part === 1 ? 3 : 2
    note(cable, n, v)
    return () => note(cable, n, 0)
  }
  return { configure, quiet, tick, note, input, setTempo, close: () => player.close() }
}

// Use the same APC1 contract for the compiled instrument and local editor builds.
// Only the initial patch differs. All incoming panel events go to the unmodified
// C++ instrument, including playback, recording, polyphony and file operations.
export async function surfaceProgram(bin, external, tempo, bank = null) {
  const player = await simulator(bin)
  const queue = []
  let mapped = false
  const send = (cable, bytes) => {
    if (!mapped || !bank?.handle(state.panel, cable, bytes)) queue.push({ cable, bytes })
  }
  const tap = (n) => {
    send(1, [144, n, 127])
    send(1, [128, n, 0])
  }
  let lastPanel, lastBank, lastView
  const state = player.block()
  if (external) {
    // Standard preset 0. Assign register one to MIDI Out 1 and turn off
    // the second register. No parallel synth is mixed into the rack output.
    tap(65)
    tap(address(8))
    tap(address(32))
    tap(64)
    tap(address(9))
    tap(66)
    let delta = tempo - (state.panel[53] + 256 * state.panel[54])
    while (delta) {
      const n = Math.sign(delta) * Math.min(63, Math.abs(delta))
      send(1, [176, 55, (128 + n) % 128])
      delta -= n
    }
    tap(64)
    block()
  }
  mapped = true
  function block(read = true) {
    const data = player.block(read && queue.length ? batch(queue).events : null)
    if (!bank) return data
    const key =
      data.panel[40] + 256 * data.panel[41] + 65536 * data.panel[42] + 16777216 * data.panel[55]
    if (key !== lastView || lastBank !== bank.state() || read) {
      lastView = key
      lastBank = bank.state()
      lastPanel = bank.paint(data.panel)
    }
    return { ...data, panel: lastPanel }
  }
  function panic() {
    queue.length = 0
    tap(81)
    block()
  }
  return {
    send,
    tap,
    block,
    panic,
    frame: () => (bank ? bank.paint(state.panel) : state.panel.slice()),
    close: () => player.close(),
  }
}

// An external MIDI controller for local MM2 groups. Program the original
// APC instrument through its own Assign and 32 steps pages. The C++ instrument
// owns the clock, note gates, MIDI destinations and 32-step wrap.
export async function makeController(bin) {
  const player = await simulator(bin)
  const events = []
  const panel = (n, on) => events.push(1, on ? 144 : 128, n, on ? 127 : 0)
  const tap = (n) => {
    panel(n, true)
    panel(n, false)
  }
  const pad = (i) => tap(address(i))
  const parts = [0, 1, 9]
  const previous = parts.map(() => Array(32).fill(''))
  let state
  function block() {
    state = player.block(events)
    events.length = 0
    return state
  }
  for (const [channel, slot] of parts.entries()) {
    tap(64)
    tap(slot >= 8 ? 71 : 70)
    pad(slot % 8)
    const { panel: m } = block()
    for (let j = 0; j < 16; j++) if (m[94 + (j >> 3)] & (1 << (j & 7))) pad(j + 8)
    tap(65)
    pad(8)
    pad(32 + channel)
    tap(64)
    pad(8)
    tap(66)
    const { panel: led } = block()
    for (let i = 0; i < 32; i++) if (led[address(i + 8)] & 128) pad(i + 8)
  }
  block()
  let requested = state.panel[53] + 256 * state.panel[54]
  function load(rows, bpm) {
    let delta = bpm - requested
    requested = bpm
    while (delta) {
      const n = Math.sign(delta) * Math.min(63, Math.abs(delta))
      events.push(1, 176, 55, (128 + n) % 128)
      delta -= n
    }
    for (const [channel, slot] of parts.entries()) {
      let selected = false
      for (let i = 0; i < 32; i++) {
        const hits = rows[channel]?.[i] ?? []
        const value = hits.map(({ n, v }) => n + '@' + v).join(',')
        if (previous[channel][i] === value) continue
        if (!selected) {
          tap(slot >= 8 ? 71 : 70)
          pad(slot % 8)
          selected = true
        }
        if (previous[channel][i]) pad(i + 8)
        if (hits.length) {
          panel(address(i + 8), true)
          for (const { n, v } of hits) events.push(0, 144, n, v, 0, 128, n, 0)
          panel(address(i + 8), false)
        }
        previous[channel][i] = value
      }
    }
  }
  return {
    block,
    load,
    start: () => tap(91),
    stop() {
      tap(81)
      block()
    },
    close: () => player.close(),
  }
}
