import {attack} from './ports.js'

// Only live Voices deliveries can start an oscillator. No microphone, PCM
// transport, saved trace replay or shared switch for another person's output.
export function listenControl(button,warn) {
  let context,bus,state
  const voices=new Set()
  function label() {
    button.textContent=context?'Mute':'Listen'
    button.setAttribute('aria-pressed',String(!!context))
    button.disabled=!context && (!state || state.paused || !state.peers.some(p=>p.role==='synth'))
  }
  function mute() {
    const old=context
    context=bus=null
    voices.clear()
    old?.close().catch(()=>{})
    label()
  }
  function release(voice) {
    voices.delete(voice)
    const t=context.currentTime
    voice.gain.gain.cancelScheduledValues(t)
    voice.gain.gain.setTargetAtTime(0,t,.006)
    voice.tone.stop(t+.04)
  }
  function update(snapshot) {
    state=snapshot
    if (!state || state.paused || !state.peers.some(p=>p.role==='synth')) return mute()
    label()
    if (!context) return
    bus.gain.setTargetAtTime(state.level/100,context.currentTime,.01)
    const live=new Set(state.peers.map(p=>p.gen))
    for (const voice of voices) if (voice.owners.some(id=>!live.has(id))) release(voice)
  }
  function play({bytes,via,gen}) {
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
  button.onclick=async()=>{
    if (context) return mute()
    let active
    try {
      active=context=new AudioContext({latencyHint:'interactive'})
      bus=context.createGain()
      bus.gain.value=state.level/100
      bus.connect(context.destination)
      label()
      await active.resume()
    } catch {
      if (context===active) { mute(); warn('Audio unavailable. Check this browser’s playback settings.') }
    }
  }
  document.addEventListener('visibilitychange',()=>{ if (document.hidden) mute() })
  window.addEventListener('pagehide',mute)
  button.hidden=false
  label()
  return {update,play}
}
