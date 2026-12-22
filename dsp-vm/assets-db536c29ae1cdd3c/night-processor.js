import { Night } from './night-engine.js'

class NightProcessor extends AudioWorkletProcessor {
  constructor({ processorOptions: { module, card, commands } }) {
    super()
    this.voice = new Night(module)
    this.voice.w.boot(card,0)
    this.phase = 64
    this.clock = 0
    this.frame = 0
    this.presses = []
    for (const command of commands) this.input(command)
    this.port.onmessage = ({ data }) => this.input(data)
  }
  input(cmd) {
    // A quick tap can arrive in one message batch during context startup.
    // Only the live surface supplies a minimum gate. Score times stay intact.
    this.clock = 0
    const [status,key] = cmd
    if (status===255) this.presses.length=0
    if (status===144) {
      if (this.presses.length===48) this.presses.length=0
      const duration = this.voice.state()[0]===2 ? 4800 : 960
      this.presses.push({key,end:this.frame+duration,up:false})
    } else if (status===128) {
      const press=this.presses.find(p=>p.key===key && !p.up)
      if (press) press.up=true
      return
    }
    this.voice.w.send(...cmd)
  }
  release() {
    // Preserve FIFO Note Off order even if the new sound has a shorter gate.
    for (let i=0;i<this.presses.length;i++) {
      const p=this.presses[i]
      if (!p.up || p.end>this.frame) continue
      if (this.presses.some((old,j)=>j<i && old.key===p.key)) continue
      this.voice.w.send(128,p.key,0,1)
      this.presses.splice(i--,1)
    }
  }
  process(_, outputs) {
    const [left,right] = outputs[0]
    const voice = this.voice
    for (let i=0;i<left.length;i++) {
      if (this.phase === 64) {
        this.release()
        voice.block()
        this.frame+=64
        this.phase = 0
      }
      left[i] = voice.left[this.phase] / 32768
      right[i] = voice.right[this.phase++] / 32768
    }
    if (!this.clock) this.port.postMessage(voice.state().slice())
    this.clock = (this.clock+1)%16
    return true
  }
}
registerProcessor('night-keys',NightProcessor)
