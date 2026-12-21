// Adapt 48-frame Live blocks to the browser's quantum without moving the note clock.
class Reed extends AudioWorkletProcessor {
  constructor({processorOptions:{module,settings}}) {
    super()
    this.w = new WebAssembly.Instance(module).exports
    this.w._initialize()
    this.w.configure(...settings)
    this.offset = 48
    this.frame = 0
    this.taps = new Map()
    this.port.onmessage = ({data}) => {
      const [action,a,b,c] = data
      const w = this.w
      if (action === 'stop') {
        this.taps.clear()
        w.stop_all()
        this.offset = 48
      } else if (action === 'note') {
        const id = a*128+b
        if (a !== 0) {
          if (c) this.taps.set(id,{end:this.frame+960,up:false})
          else {
            const tap = this.taps.get(id)
            if (tap && tap.end > this.frame) { tap.up=true; return }
            this.taps.delete(id)
          }
        }
        w.key_event(a,b,c,0)
      } else if (action === 'pedal') w.pedal(a)
      else if (action === 'bank') w.select_bank(a,b)
      else if (action === 'controls') w.controls(a,b)
    }
  }
  process(_,outputs) {
    const [l,r] = outputs[0]
    for (let i=0;i<l.length;i++) {
      if (this.offset === 48) {
        for (const [id,tap] of this.taps) if (tap.up && tap.end <= this.frame) {
          this.w.key_event(id>>7,id&127,0,0)
          this.taps.delete(id)
        }
        const p = this.w.process(48)
        this.samples ??= new Int16Array(this.w.memory.buffer,p,96)
        this.offset=0
        this.frame+=48
      }
      l[i]=this.samples[this.offset*2]/32768
      r[i]=this.samples[this.offset*2+1]/32768
      this.offset++
    }
    return true
  }
}
registerProcessor('reed-room',Reed)
