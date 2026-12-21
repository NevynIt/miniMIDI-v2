// One output gate per document. Only the header button creates a context.
// A pending resume or module load must lose its authority as soon as we mute.
export function soundToggle({start, stop, warn, hide = false, options = {}}) {
  const button = document.querySelector('button[data-sound]')
  let session
  function paint() {
    button.textContent = session ? 'Mute sound' : 'Enable sound'
    button.setAttribute('aria-pressed', String(!!session))
  }
  function mute() {
    const old = session
    if (!old) return
    session = undefined
    paint()
    // Close the last edge synchronously, including any queued/decaying voices.
    old.output.gain.cancelScheduledValues(old.context.currentTime)
    old.output.gain.value = 0
    old.output.disconnect()
    try { stop?.() }
    finally { old.context.close().catch(()=>{}) }
  }
  function enable() {
    let context
    try {
      context = new AudioContext({latencyHint:'interactive', ...options})
      const output = context.createGain()
      output.connect(context.destination)
      const current = () => session?.context === context
      const next = session = {context,output,current}
      paint()
      next.ready = context.resume().then(() => {
        if (current()) return start(next)
      }).catch(() => {
        if (!current()) return
        mute()
        warn('Sound unavailable. Check your browser’s audio settings and try again.')
      })
    } catch {
      if (session) mute()
      else context?.close().catch(()=>{})
      warn('Sound unavailable. Check your browser’s audio settings and try again.')
    }
  }
  button.onclick = () => session ? mute() : enable()
  window.addEventListener('pagehide',mute)
  if (hide) document.addEventListener('visibilitychange',()=>{ if (document.hidden) mute() })
  paint()
  return {mute, get on(){ return !!session }, get ready(){ return session?.ready }}
}
