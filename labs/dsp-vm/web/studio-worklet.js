import { Machine, BLOCK, panic } from './machine.js'
import { append, PERIOD } from './tape.js'
class StudioProcessor extends AudioWorkletProcessor {
  constructor(options) {
    super()
    this.module = options.processorOptions.module
    this.queue = []
    this.history = []
    this.serial = 0
    this.paused = false
    this.port.onmessage = ({ data }) => {
      try {
        this.command(data)
      } catch (e) {
        this.port.postMessage({ error: e.message })
      }
    }
  }
  command(d) {
    if (d.cmd === 'install') {
      const m = new Machine(this.module, sampleRate, [d.image], false)
      this.m = m
      this.rev = d.rev
      this.paused = false
      this.resume = null
      this.history = []
      this.queue = []
      this.serial = 0
      this.settings(d)
    } else if (d.cmd === 'settings') this.settings(d)
    else if (d.cmd === 'event' && !this.paused) {
      // A scheduled attack must not survive its device or an all-off command.
      if (d.e[1] === 6) this.queue = []
      if (d.e[1] === 3) this.queue = this.queue.filter((entry) => entry.e[2] !== d.e[2])
      if (this.queue.length === 128) this.queue = [{ e: panic, when: 0 }]
      else this.queue.push({ e: d.e, when: d.when || 0 })
    } else if (d.cmd === 'capture' || d.cmd === 'pause') this.request = d.cmd
    else if (d.cmd === 'resume') {
      this.resume = d.data
      this.paused = false
      this.queue = []
      this.history = []
      this.request = null
    }
  }
  settings(d) {
    this.debug = d.debug
    this.arm = d.arm
    this.watches = d.watches
    this.seconds = d.seconds
    this.m.rules(d.stops)
    if (d.clear || !this.arm) this.history = []
  }
  process([input], [out]) {
    if (this.paused || !this.m) return true
    const m = this.m,
      f = m.f
    try {
      if (out[0].length !== BLOCK) throw Error('Studio needs 128-frame audio blocks')
      const pending = this.resume
      this.resume = null
      let record = this.arm || this.debug || this.request || pending
      if (pending) m.restore(pending.state)
      const events = pending?.events || []
      if (!pending && this.queue.length) {
        const later = []
        for (const entry of this.queue) {
          if (entry.when >= currentFrame + BLOCK) {
            later.push(entry)
            continue
          }
          events.push([Math.max(0, entry.when - currentFrame), ...entry.e.slice(1)])
        }
        events.sort((a, b) => a[0] - b[0])
        this.queue = later
      }
      const inputData = pending?.input || input
      const state = record && (!this.history.length || this.serial % PERIOD === 0) ? m.snapshot() : null
      m.start(inputData, events)
      let skip = 0,
        from = 0
      if (pending) {
        m.edits(pending.edits, pending.steps)
        if (pending.idleFrame >= 0) f.rackDrive(-1, pending.idleFrame, 0, 0, 0)
        else f.rackDrive(pending.steps, -1, 0, 0, 0)
        from = m.frame
        skip = 1
      }
      const pause = this.request === 'pause'
      const status = pause ? 1 : f.rackDrive(-1, -1, +this.debug, skip, +!this.debug)
      const stopped = pause || status >= 2
      this.paused = stopped
      f.rackAudio()
      if (!stopped)
        for (let c = 0; c < out.length; c++) {
          if (from === 0) out[c].set(m.outputs[c].subarray(0, BLOCK))
          else if (from < BLOCK) out[c].set(m.outputs[c].subarray(from, BLOCK))
        }
      const midi = m.midiParts.length ? m.messages() : []
      if (!stopped && midi.length) this.port.postMessage({ rev: this.rev, midi })
      if (record) {
        const block = {
          state,
          events,
          midi,
          input: inputData.slice(0, 2).map((ch) => ch.slice()),
          audio: m.outputs[0].slice(0, BLOCK),
          lanes: this.watches.map((w) => m.read(w.cell)),
          edits: pending?.edits,
        }
        append(this.history, block, this.seconds, sampleRate)
        if (this.request || stopped) {
          this.port.postMessage({ rev: this.rev, history: this.history, steps: m.steps, status, stopped })
          this.request = null
        }
        if (!this.arm) this.history = []
      }
      if (this.serial++ % 16 === 0 || stopped) {
        const voices = []
        for (let i = 0; i < m.count; i++) voices.push([f.partInfo(i, 4), f.partInfo(i, 5)])
        this.port.postMessage({
          rev: this.rev,
          voices,
          steps: m.steps,
          bytes: this.history.bytes || 0,
          blocks: this.history.length,
        })
      }
    } catch (e) {
      this.paused = true
      this.port.postMessage({ error: e.message })
    }
    return true
  }
}
registerProcessor('studio', StudioProcessor)
