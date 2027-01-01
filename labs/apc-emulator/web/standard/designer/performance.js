// Live transport for Firmware Designer's local Q15 groups and Standard APC.
// The rack comes from a reviewed plan. The optional APC1 editor build uses
// the same local simulator as Play build on APC in the native editor.
import { registerPanel } from './register-panel.js'
import { makeReference, OP } from '../native/protocol.js'
import { frames, rate } from '../usb/io.js'
import { makeInstrument, surfaceProgram, makeController } from '../usb/session.js'

// Reuse native/protocol.js, the same MM2 lifecycle and 32-sample windows
// as Firmware Designer's replay worker. Only the trusted catalogue project
// returned for this plan can be instantiated here.
export async function openRack(binary) {
  const ref = await makeReference(binary.bin, binary.format)
  const call = (op, code = 0, value = 0) => {
    const result = ref.call(op, code, value)
    if (result.rc) throw Error('Firmware Designer returned ' + result.rc + ' for MM2 operation ' + op)
    return op === OP.command ? result.result : result.bytes
  }
  const reset = () => {
    call(OP.init)
    call(OP.service)
  }
  reset()
  return {
    reset,
    command: (key, v) => call(OP.command, key, v),
    block: () => call(OP.process),
    end: () => call(OP.stop),
  }
}

export async function preparePlayer(binary) {
  const [rack, panel] = await Promise.all([openRack(binary), makeInstrument(binary.panel)])
  const bank = registerPanel(rack, binary.bank)
  const surface = binary.grid ? await surfaceProgram(binary.panel, true, binary.tempo, bank) : null
  const instrument = binary.grid ? await surfaceProgram(binary.panel, false) : null
  const controller = binary.grid ? null : await makeController(binary.panel)
  return {
    rack,
    bank,
    panel,
    grid: binary.grid,
    direct: binary.direct,
    midiInputs: binary.midiInputs,
    surface,
    instrument,
    controller,
    close() {
      rack.end()
      panel.close()
      surface?.close()
      instrument?.close()
      controller?.close()
    },
  }
}

// AudioContext schedules PCM only. No oscillators, Web Audio instruments or
// alternate effect implementations. A MIDI-only project drives APC Live via
// the velocity window actually written by the generated group.
let context
export function performanceRack(selection, controls, player, report) {
  const { panel, grid, rack, controller } = player
  const monitor = !selection.sounds.length
  const apcPort = player.midiInputs.find((p) => ['apc', 'apcMk2'].includes(p.module))
  let webMidi
  function command(code, value) {
    const packet = rack.command(code, value)
    if (!packet) return
    const status = packet >>> 16
    const length = status >= 248 ? 1 : status >= 192 && status < 224 ? 2 : 3
    webMidi?.output([status, (packet >>> 8) & 127, packet & 127].slice(0, length), code >>> 16)
  }
  const blank = new Uint8Array(128),
    notesOut = new Uint8Array(128)
  // The controller can restart the compiled sequencer. Replay physical
  // inputs still held across that reset without merging their identities.
  const pressed = new Map(),
    values = new Map()
  function resetRack() {
    if (player.bank) player.bank.reset()
    else rack.reset()
    for (const [command, v] of values) rack.command(command, v)
    for (const [command, v] of pressed) rack.command(command, v)
  }
  const singleInput = new Map()
  function midi(port, status, n, v) {
    if (!controls.strict) return
    if (!port.cable) {
      // A standalone MIDI input has the original MM2 key interface.
      const id = ((status & 15) << 8) | n
      const off = (k) => {
        singleInput.get(k)?.()
        singleInput.delete(k)
      }
      if ((status & 240) === 176) {
        if (n === 120 || n === 123) for (const k of singleInput.keys()) if (k >> 8 === id >> 8) off(k)
      } else {
        off(id)
        if ((status & 240) === 144 && v) singleInput.set(id, play(0, n, v, true))
      }
      return
    }
    const code = (port.cable << 16) | (status << 8) | n
    command(code, v)
    if (![128, 144, 176].includes(status & 240)) return
    if (port.channel && port.channel !== 1 + (status & 15)) return
    const key = code | 0x1000
    if ((status & 240) === 144 && v) pressed.set(key, v)
    else if ((status & 240) === 128 || (status & 240) === 144) pressed.delete(key)
    else if (n === 120 || n === 123) {
      for (const k of pressed.keys()) if ((k & 0xff0f00) === (key & 0xff0f00)) pressed.delete(k)
    } else if (n < 120) values.set(code, v)
    if (selection.sequence && !running && !previousPlay && !held.size && !applied.size && !pressed.size)
      resetRack()
  }
  let analyser,
    gain,
    timer,
    next = 0,
    running = false,
    head = -1,
    previousPlay = false,
    wasHeld = false
  const held = new Map(),
    outputs = new Map(),
    applied = new Map(),
    loop = new Map()
  const programs = () => (controls.tone.value === 'rack' ? selection.sounds : [controls.tone.value])
  function graph() {
    if (controls.strict && selection.sounds.length) return
    panel.configure(
      programs().map((k) => RackModel.types[k].program),
      controls.strict,
      controls.tempo,
    )
    panel.setTempo(controls.tempo)
  }
  function sync() {
    const wanted = new Map()
    for (const hit of held.values()) wanted.set(hit.n, hit.v)
    for (const n of applied.keys())
      if (!wanted.has(n)) {
        if (player.direct) command(0x18000 | n, 0)
        else rack.command(n, 0)
        applied.delete(n)
      }
    for (const [n, v] of wanted)
      if (applied.get(n) !== v) {
        if (player.direct) command(0x19000 | n, v)
        else rack.command(n, v)
        applied.set(n, v)
      }
    if (!running && !wanted.size && !pressed.size && selection.sequence) resetRack()
  }
  function surface() {
    return controls.custom ? player.custom : controls.strict ? player.surface : player.instrument
  }
  function fromSurface(data) {
    const playing = !!data.panel[91]
    if (selection.sequence && playing !== previousPlay) {
      resetRack()
      applied.clear()
    }
    previousPlay = playing
    // The generated APC endpoint accepts raw pad indices 0..39 (offset 36).
    for (let n = 0; n < 40; n++) {
      const v = data.destinations[n + 36] & 1 ? data.velocity[n + 36] : 0
      if ((applied.get(n) || 0) === v) continue
      command((apcPort.cable << 16) | ((v ? 144 : 128) << 8) | n, v)
      if (v) applied.set(n, v)
      else applied.delete(n)
    }
    if (selection.sequence && !playing && !pressed.size && !applied.size && wasHeld) resetRack()
    wasHeld = applied.size > 0
  }
  function loopBlock() {
    const { destinations, velocity, panel: m } = controller.block()
    head = m[50]
    for (let n = 0; n < 128; n++) {
      const mask = destinations[n]
      for (let i = 0; i < 3; i++) {
        const key = 128 * i + n
        const v = mask & (1 << i) ? velocity[n] : 0
        const entry = loop.get(key)
        if ((entry?.v || 0) === v) continue
        if (entry) {
          entry.off()
          loop.delete(key)
        }
        if (v) loop.set(key, { v, off: play([0, 1, 9][i], n, v, false) })
      }
    }
  }
  function render(samples) {
    let last, data
    for (let pos = 0; pos < frames; pos += 32) {
      if (controller && running) loopBlock()
      let pcm
      if (grid) {
        data = surface().block(pos === 0)
        if (controls.strict) fromSurface(data)
        else pcm = data.audio
      }
      if (controls.strict) {
        last = rack.block()
        pcm = new Int16Array(last.buffer, last.byteOffset, 32)
      }
      if (pcm) for (let j = 0; j < 32; j++) samples[pos + j] = pcm[j] / 32768
    }
    if (webMidi) {
      if (controls.strict) {
        const velocity = last.subarray(128)
        for (let i = 0; i < 128; i++) notesOut[i] = Number(velocity[i] > 0)
        webMidi.feedback(data?.panel ?? blank, player.direct ? blank : notesOut, velocity)
      } else if (data) webMidi.feedback(data.panel, data.destinations, data.velocity)
    }
    if (controls.strict && monitor) {
      for (let n = 0; n < 128; n++) {
        const v = last[n + 128]
        if ((outputs.get(n) || 0) === v) continue
        if (!selection.bridge && outputs.has(n)) panel.note(0, n, 0)
        if (v) {
          if (!selection.bridge) panel.note(0, n, v)
          outputs.set(n, v)
        } else outputs.delete(n)
      }
    }
    if (controls.strict ? monitor && !selection.bridge : !grid) {
      const pcm = panel.tick()
      for (let i = 0; i < frames; i++) samples[i] = pcm[i] / 32768
    }
  }
  function mix() {
    if (gain) gain.gain.setTargetAtTime(controls.volume.value / 100, context.currentTime, 0.01)
  }
  function pump() {
    if (!gain) return
    clearTimeout(timer)
    try {
      const time = context.currentTime
      if (!next || next < time || next > time + 0.1) next = time + 0.009
      while (next < time + 0.019) {
        const buffer = context.createBuffer(1, frames, rate)
        const samples = buffer.getChannelData(0)
        render(samples)
        const src = context.createBufferSource()
        src.buffer = buffer
        src.connect(gain)
        src.onended = pump
        src.start(next)
        next += frames / rate
      }
      timer = setTimeout(pump, Math.max(3, (next - time - 0.018) * 1000))
    } catch (error) {
      silence()
      report('Playback stopped. ' + error.message)
    }
  }
  function start() {
    if (!context) context = new AudioContext({ sampleRate: rate, latencyHint: 'interactive' })
    if (context.state !== 'running') context.resume()
    if (gain) return
    analyser = context.createAnalyser()
    analyser.fftSize = 1024
    gain = context.createGain()
    gain.connect(analyser).connect(context.destination)
    mix()
    pump()
  }
  function play(slot, n, v, live) {
    if (!gain) return () => {}
    if (!controls.strict) return panel.input(slot, n, v, live)
    if (slot !== 0 && !live) return () => {}
    const id = {}
    held.set(id, { n, v })
    sync()
    return () => {
      held.delete(id)
      sync()
    }
  }
  function silence() {
    clearTimeout(timer)
    gain?.disconnect()
    analyser?.disconnect()
    gain = analyser = null
    next = 0
    surface()?.panic()
    previousPlay = wasHeld = false
    resetTransport(false)
    panel.quiet()
    if (player.bank) player.bank.reset()
    else rack.reset()
    webMidi?.reset()
    webMidi?.feedback(blank, blank, blank)
    values.clear()
    pressed.clear()
    singleInput.clear()
    held.clear()
    outputs.clear()
    applied.clear()
  }
  function voices() {
    if (!controls.strict) return []
    const notes = monitor
      ? [...outputs.keys()]
      : [
          ...[...pressed.keys()].map((k) => k & 127),
          ...[...applied.keys()].map((n) => (grid ? n + 36 : n)),
        ]
    return [...new Set(notes)].map((note) => ({ note }))
  }
  function resetTransport(on) {
    running = on
    head = -1
    for (const entry of loop.values()) entry.off()
    loop.clear()
    if (controller) {
      if (on) controller.start()
      else controller.stop()
    }
    if (controls.strict && selection.sequence) {
      resetRack()
      applied.clear()
      sync()
    }
  }
  return {
    start,
    mix,
    graph,
    play,
    voices,
    scope: () => analyser,
    silence,
    surface,
    midi,
    attach(ports) {
      webMidi = ports
    },
    resetTransport,
    head: () => head,
    load: (rows, bpm) => controller?.load(rows, bpm),
    dispose() {
      silence()
      player.close()
    },
  }
}
