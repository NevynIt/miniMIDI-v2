// AudioWorklet scope. Translate the session's output ports into five mono VM
// lanes. Both return buses and the final stereo sum run on the same clock.
class RigMixer extends AudioWorkletProcessor {
  constructor({processorOptions:{module}}) {
    super()
    const f = this.f = new WebAssembly.Instance(module).exports
    f._initialize()
    this.samples = new Float32Array(f.memory.buffer, f.render(0), 128)
    this.peaks = new Uint16Array(f.memory.buffer, f.meters(), 9)
    this.max = new Uint16Array(9)
    this.last = currentFrame
    this.queue = []
    this.master = 0
    this.used = Array.from({length:5}, () => new Set())
    this.port.onmessage = ({data:m}) => {
      if (m.type === 'state') this.configure(m.rig)
      if (m.type === 'midi') {
        if (this.queue.length >= 1024) return this.silence()
        let i = this.queue.length
        while (i && this.queue[i-1].frame > m.frame) i--
        this.queue.splice(i,0,m)
      }
      if (m.type === 'release') {
        const matches = i => m.index === undefined || m.index === i
        this.queue = this.queue.filter(e => !matches(e.index) || m.source !== e.source)
        this.used.forEach((sources,i) => {
          if (!matches(i) || !sources.delete(m.source)) return
          if (f.midi(i,0,m.source,0,0,0,0)) {
            // A script with its own held-key table needed a full local reset.
            // Keep the editor values and VM parameters in sync.
            sources.clear()
            for (const [cc,value] of Object.entries(this.rig.players[i].cc))
              f.midi(i,0,1,176,+cc,value,1)
          }
        })
      }
      if (m.type === 'panic') this.silence()
      if (m.type === 'record') {
        if (m.start) {
          this.take = new Int16Array(24576)
          this.at = this.recorded = 0
        } else if (this.take) this.flush(true)
      }
    }
  }

  silence() {
    this.f.silence()
    this.queue.length = 0
    if (this.rig) this.configure(this.rig, true)
  }

  configure(rig, reset = false) {
    const f = this.f
    rig.players.forEach((p,i) => {
      const was = this.rig?.players[i]
      const reload = p?.id !== was?.id || p?.kind !== was?.kind
      if (reload) {
        this.queue = this.queue.filter(e => e.index !== i)
        if (!f.program(i,p?.kind ?? -1)) throw new Error('VM program could not load')
      }
      if (reload || reset) this.used[i].clear()
      if (p) for (const [cc,value] of Object.entries(p.cc))
        if (reload || reset || was.cc[cc] !== value) f.midi(i,0,1,176,+cc,value,1)
    })
    const solo = rig.strips.some((s,i) => i < 5 && s.solo && rig.players[i])
    const soloBus = rig.strips.some((s,i) => i >= 5 && s.solo)
    rig.strips.forEach((s,i) => {
      const muted = s.mute || (i < 5 && solo && !s.solo)
      // Soloing a return keeps its upstream sends active.
      const mask = soloBus && !s.solo ? s.routes & 12 : s.routes
      f.strip(i, mask, s.level | (s.pan << 8) | (muted << 16), s.fx)
    })
    this.rig = rig
    this.master = rig.master
  }

  flush(done) {
    this.port.postMessage({type:'pcm', samples:this.take.subarray(0,this.at), done})
    this.at = 0
    if (done) this.take = null
  }

  process(_, [[left, right]]) {
    for (let i = 0; i < left.length; i += 64) {
      const at = currentFrame + i
      while (this.queue.length && this.queue[0].frame < at + 64) {
        const {id, index, frame, source, bytes, inlet} = this.queue.shift()
        if (id !== this.rig?.players[index]?.id) continue
        this.used[index].add(source)
        this.f.midi(index, Math.max(0, frame - at), source, bytes[0], bytes[1], bytes[2], inlet)
      }
      this.f.render(this.master)
      for (let j = 0; j < 64; ++j) {
        left[i+j] = this.samples[j]
        right[i+j] = this.samples[j+64]
        if (this.take) {
          this.take[this.at++] = left[i+j] * 32768
          this.take[this.at++] = right[i+j] * 32768
          if (++this.recorded >= sampleRate*120) this.flush(true)
          else if (this.at === this.take.length) this.flush(false)
        }
      }
      for (let j = 0; j < 9; ++j) this.max[j] = Math.max(this.max[j],this.peaks[j])
    }
    if (currentFrame - this.last >= sampleRate / 24) {
      this.port.postMessage({type:'levels', peaks:this.max})
      this.max.fill(0)
      this.last = currentFrame
    }
    return true
  }
}
registerProcessor('studio', RigMixer)
