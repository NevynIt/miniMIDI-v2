import { Engine } from './engine.js'

class Processor extends AudioWorkletProcessor {
  constructor(options) {
    super()
    this.vm = new Engine(options.processorOptions.module)
    this.rev = 0
    this.bp = -1
    this.event = 6
    this.mix = 1
    this.counter = 0
    this.port.onmessage = ({ data }) => {
      const v = this.vm
      switch (data.kind) {
        case 'load':
          v.build(data.image, sampleRate, !!this.rev && data.keep)
          this.meters = data.meters
          this.rev = data.rev
          this.bp = -1
          this.freeze = false
          this.failed = false
          this.event = data.keep ? 6 : 1
          break
        case 'value':
          v.f.control(data.id, data.value)
          break
        case 'cc':
          v.f.midi(data.cc, data.value)
          break
        case 'event':
          this.event = data.event
          break
        case 'mix':
          this.mix = data.mix
          break
        case 'break':
          this.bp = data.pc
          this.freeze = data.pc === -1
          break
        case 'record':
          this.record = data.on
          break
      }
    }
  }
  process([input], [output]) {
    if (!this.rev) return true
    const n = output[0].length,
      v = this.vm,
      f = v.f
    if (n > 256) return true
    for (let i = 0; i < v.ins; i++) {
      const channel = input[i] || (input.length === 1 ? input[0] : null)
      if (channel) v.inputs[i].set(channel)
      else v.inputs[i].fill(0)
    }
    const result = this.failed ? 0 : f.render(n, this.event, this.bp)
    if (result || this.freeze) {
      if (!this.failed)
        this.port.postMessage({
          kind: 'capture',
          rev: this.rev,
          state: v.snapshot(),
          event: this.event,
          inputs: v.inputs.slice(0, v.ins).map((ch) => ch.slice(0, n)),
          n,
          bp: result > 0 ? this.bp : -1,
          failed: result < 0,
          outputs: v.outputs.slice(0, v.outs).map((ch) => ch.slice(0, n)),
        })
      this.bp = -1
      this.freeze = false
    }
    if (result < 0) this.failed = true
    this.event = 6
    for (let i = 0; i < output.length; i++) {
      const dry = v.ins ? v.inputs[i % v.ins] : null,
        wet = v.outs ? v.outputs[i % v.outs] : null,
        dest = output[i]
      for (let j = 0; j < n; j++) {
        const d = dry ? dry[j] : 0
        dest[j] = this.failed ? d : d * (1 - this.mix) + (wet ? wet[j] : 0) * this.mix
      }
    }
    if (this.record) this.port.postMessage({ kind: 'record', samples: output })
    if (++this.counter % 12 === 0) {
      this.port.postMessage({
        kind: 'monitor',
        rev: this.rev,
        steps: f.steps(),
        cost: f.cost(),
        meters: this.meters?.map((i) => f.value(i)),
      })
    }
    return true
  }
}
registerProcessor('dsp-vm', Processor)
