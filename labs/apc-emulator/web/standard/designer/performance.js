// Live transport for Firmware Designer's local Q15 groups and Standard APC.
// The rack comes from a reviewed plan. The optional APC1 editor build uses
// the same local simulator as Play build on APC in the native editor.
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
    return result.bytes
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
  const surface = binary.grid ? await surfaceProgram(binary.panel, true, binary.tempo) : null
  const instrument = binary.grid ? await surfaceProgram(binary.panel, false) : null
  const controller = binary.grid ? null : await makeController(binary.panel)
  return {
    rack,
    panel,
    grid: binary.grid,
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
        rack.command(n, 0)
        applied.delete(n)
      }
    for (const [n, v] of wanted)
      if (applied.get(n) !== v) {
        rack.command(n, v)
        applied.set(n, v)
      }
    if (!running && !wanted.size && selection.sequence) rack.reset()
  }
  function surface() {
    return controls.custom ? player.custom : controls.strict ? player.surface : player.instrument
  }
  function fromSurface(data) {
    const playing = !!data.panel[91]
    if (selection.sequence && playing !== previousPlay) {
      rack.reset()
      applied.clear()
    }
    previousPlay = playing
    // The generated APC endpoint accepts raw pad indices 0..39 (offset 36).
    for (let n = 0; n < 40; n++) {
      const v = data.destinations[n + 36] & 1 ? data.velocity[n + 36] : 0
      if ((applied.get(n) || 0) === v) continue
      rack.command(n, v)
      if (v) applied.set(n, v)
      else applied.delete(n)
    }
    if (selection.sequence && !playing && !applied.size && wasHeld) rack.reset()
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
    let last
    for (let pos = 0; pos < frames; pos += 32) {
      if (controller && running) loopBlock()
      let pcm
      if (grid) {
        const data = surface().block(pos === 0)
        if (controls.strict) fromSurface(data)
        else pcm = data.audio
      }
      if (controls.strict) {
        last = rack.block()
        pcm = new Int16Array(last.buffer, last.byteOffset, 32)
      }
      if (pcm) for (let j = 0; j < 32; j++) samples[pos + j] = pcm[j] / 32768
    }
    if (controls.strict && monitor) {
      for (let n = 0; n < 128; n++) {
        const v = last[n + 128]
        if ((outputs.get(n) || 0) === v) continue
        if (outputs.has(n)) panel.note(0, n, 0)
        if (v) {
          panel.note(0, n, v)
          outputs.set(n, v)
        } else outputs.delete(n)
      }
    }
    if (controls.strict ? monitor : !grid) {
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
    rack.reset()
    held.clear()
    outputs.clear()
    applied.clear()
  }
  function voices() {
    if (!controls.strict) return []
    return monitor
      ? [...outputs.keys()].map((note) => ({ note }))
      : [...applied.keys()].map((n) => ({ note: grid ? n + 36 : n }))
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
      rack.reset()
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
    resetTransport,
    head: () => head,
    load: (rows, bpm) => controller?.load(rows, bpm),
    dispose() {
      silence()
      player.close()
    },
  }
}
