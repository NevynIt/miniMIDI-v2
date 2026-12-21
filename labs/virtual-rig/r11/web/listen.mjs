import {soundToggle} from './sound.js'
import {attack,clock} from './ports.js'

// With a synth present, only live Voices deliveries can sound. A lone
// controller can audition its own notes locally while waiting for a session.
export function listenControl(button,warn) {
  let context,bus,state
  const voices=new Set(), pending=new Set()
  const hasSynth=()=>state?.peers.some(p=>p.role==='synth')
  const sound=soundToggle({
    warn, hide:true,
    start({context:ctx,output}) {
      context=ctx
      bus=ctx.createGain()
      bus.gain.value=state.level/100
      bus.connect(output)
    },
    stop() {
      for (const id of pending) clearTimeout(id)
      pending.clear()
      context=bus=null
      voices.clear()
    }
  })
  function release(voice) {
    voices.delete(voice)
    const t=context.currentTime
    voice.gain.gain.cancelScheduledValues(t)
    voice.gain.gain.setTargetAtTime(0,t,.006)
    voice.tone.stop(t+.04)
  }
  function update(snapshot) {
    const hadSynth=hasSynth()
    state=snapshot
    button.disabled=!state || state.paused
    if (button.disabled || hadSynth!==hasSynth()) return sound.mute()
    if (!context) return
    bus.gain.setTargetAtTime(state.level/100,context.currentTime,.01)
    const live=new Set(state.peers.map(p=>p.gen))
    for (const voice of voices) if (voice.owners.some(id=>!live.has(id))) release(voice)
  }
  function play(event) {
    // The first pad can reach the room before the browser finishes resume.
    if (!context && sound.active) {
      const ready=sound.ready
      return ready.then(()=>{ if (context && ready===sound.ready) play(event) })
    }
    const {bytes,via,gen}=event
    if (!context || context.state!=='running') return
    const [status,key,velocity]=bytes
    const owners=[...via,gen]
    const tag=owners.join('/')+':'+(status&15)+':'+key
    if (!attack(bytes)) {
      for (const voice of voices) if (voice.tag===tag) { release(voice); break }
      return
    }
    if (voices.size>=24) return
    const tone=context.createOscillator(),gain=context.createGain()
    const t=context.currentTime
    tone.type='triangle'
    tone.frequency.value=440*2**((key-69)/12)
    gain.gain.value=0
    gain.gain.setTargetAtTime(.035*velocity/127,t,.003)
    tone.connect(gain).connect(bus)
    const voice={owners,tag,gain,tone}
    voices.add(voice)
    tone.onended=()=>{ voices.delete(voice); tone.disconnect(); gain.disconnect() }
    tone.start(t)
    // A cut return path or suspended client must not leave a permanent tone.
    tone.stop(t+30)
  }
  function preview(events,gen) {
    if (!sound.active || hasSynth()) return
    for (const {bytes,due} of events) {
      if (![8,9].includes(bytes[0]>>4)) continue
      const id=setTimeout(()=>{
        pending.delete(id)
        if (!hasSynth()) play({bytes,via:[],gen})
      },Math.max(0,due-clock()))
      pending.add(id)
    }
  }
  return {update,play,preview}
}
