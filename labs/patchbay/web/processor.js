import { Renderer } from './engine.js'
class PatchProcessor extends AudioWorkletProcessor {
  constructor(opts) {
    super()
    this.rig = new Renderer(opts.processorOptions.module, (msg) => this.port.postMessage(msg))
    this.port.onmessage = ({ data }) => this.rig.receive(data)
  }
  process(_, outputs) {
    this.rig.process(outputs[0][0], outputs[0][1])
    return true
  }
}
registerProcessor('patchbay', PatchProcessor)
