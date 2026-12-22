// The preference belongs to this origin. The output belongs to this document.
// Neither a restore nor a storage event may create or resume an audio context.
export function soundToggle({start, stop, warn, changed, wake, canStart, hide = false, options = {}}) {
  const button = document.querySelector('button[data-sound]')
  const key = 'minimidi.sound'
  let session, enabled = false, localOnly = false

  function apply(on) {
    enabled = on
    if (!enabled) mute()
    button.textContent = enabled ? 'Mute sound' : 'Enable sound'
    button.setAttribute('aria-pressed', String(enabled))
    changed?.(enabled)
  }
  function restore() {
    let on = enabled
    try {
      if (!localOnly) on = localStorage.getItem(key) === 'on'
    } catch { /* Keep this page's choice when storage is blocked. */ }
    apply(on)
  }
  window.addEventListener('pageshow',restore)
  window.addEventListener('storage',event => {
    if (event.key !== key && event.key !== null) return
    try {
      if (event.storageArea && event.storageArea !== localStorage) return
    } catch { return }
    localOnly = false
    apply(event.newValue === 'on')
  })
  button.onclick = () => {
    apply(!enabled)
    try {
      localStorage.setItem(key, enabled ? 'on' : 'off')
      localOnly = false
    } catch { localOnly = true }
    if (enabled) activate()
  }

  // Page hides, Panic and a monitor handoff release only this output. A
  // pending resume or module load must lose its authority as soon as we mute.
  function mute() {
    const old = session
    if (!old) return
    session = undefined
    old.output.gain.cancelScheduledValues(old.context.currentTime)
    old.output.gain.value = 0
    old.output.disconnect()
    try { stop?.() }
    finally { old.context.close().catch(()=>{}) }
  }
  function activate() {
    if (!enabled || button.disabled || session || (canStart && !canStart())) return
    let context
    try {
      context = new AudioContext({latencyHint:'interactive', ...options})
      const output = context.createGain()
      output.connect(context.destination)
      const current = () => session?.context === context
      const next = session = {context,output,current}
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
  // Capture before the first note, including a key or pad played on press.
  function interact(event) {
    if (!enabled || !event.isTrusted || button.disabled) return
    const target = event.target
    if (event.type === 'keydown') {
      if (event.repeat || event.ctrlKey || event.altKey || event.metaKey ||
          ['Tab','Escape','Shift','Control','Alt','Meta'].includes(event.key)) return
      if (target === button && ['Enter',' '].includes(event.key)) return
    } else if (target === button) return
    if (target.closest?.('a,#panic,#allOff,#reset,#connection,#plug')) return
    // A touch press can precede the browser's first usable activation.
    if (session?.context.state === 'suspended') session.context.resume().catch(()=>{})
    else if (!session && (!wake || wake(event))) activate()
  }
  for (const type of ['pointerdown','keydown','click'])
    window.addEventListener(type,interact,true)
  window.addEventListener('pagehide',mute)
  if (hide) document.addEventListener('visibilitychange',()=>{ if (document.hidden) mute() })
  restore()
  return {mute, activate, get enabled(){ return enabled },
    get active(){ return !!session }, get ready(){ return session?.ready }}
}
