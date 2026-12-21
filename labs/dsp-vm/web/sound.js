// One local monitor gate. The VM, recording, MIDI routing and WAV exports keep running.
(() => {
  const button = document.getElementById('soundToggle')
  const hint = document.getElementById('soundHint')
  const key = 'minimidi.sound'
  let preferred = false, hidden = false, storage
  try { storage = window.localStorage } catch { /* Storage may be blocked. */ }
  const buses = new Map()
  // Include paused players and even a play() whose first event is still queued.
  // Weak references let edits replace short-lived players without retaining their WAVs.
  const players = new Set()
  const gated = new WeakSet()
  let enabled = false, audible = false, hintTimer
  function remind() {
    if (enabled || !hint.hidden) return
    hint.hidden = false
    clearTimeout(hintTimer)
    hintTimer = setTimeout(() => { hint.hidden = true }, 2700)
  }
  function output(context) {
    if (buses.has(context)) return buses.get(context)
    const bus = context.createGain()
    bus.gain.value = +audible
    bus.connect(context.destination)
    buses.set(context,bus)
    context.addEventListener('statechange', () => {
      if (context.state === 'closed') buses.delete(context)
    })
    remind()
    return bus
  }
  // Manage only our own mute. Preserve a listener's per-player mute and volume.
  function sync(player) {
    if (!audible && !player.muted) {
      gated.add(player)
      player.muted = true
    } else if (audible && gated.delete(player)) player.muted = false
  }
  function media(player) {
    players.add(new WeakRef(player))
    sync(player)
    player.addEventListener('play', () => {
      sync(player)
      remind()
    })
    player.addEventListener('volumechange', () => sync(player))
    return player
  }
  function monitor(on) {
    if (audible === on) return
    audible = on
    for (const [ctx,bus] of buses) {
      if (ctx.state === 'closed') buses.delete(ctx)
      else bus.gain.value = +on
    }
    for (const ref of players) {
      const player = ref.deref()
      if (player) sync(player)
      else players.delete(ref)
    }
  }
  function change(on) {
    if (!on) monitor(false)
    if (enabled === on) return
    enabled = on
    hint.hidden = true
    button.setAttribute('aria-pressed',String(on))
    button.lastChild.textContent = on ? 'Mute sound' : 'Enable sound'
    button.dispatchEvent(new Event('soundchange'))
  }
  // Space belongs to the focused button even on instruments with a sustain shortcut.
  for (const name of ['keydown','keyup']) button.addEventListener(name, e => {
    if (e.code === 'Space') e.stopPropagation()
  })
  // Only an explicit toggle writes the shared preference. Navigation mutes
  // this page temporarily, including when it enters the back/forward cache.
  function restore() {
    hidden = false
    try {
      if (storage) preferred = storage.getItem(key) === 'on'
    } catch { storage = null }
    change(preferred)
  }
  button.addEventListener('click', () => {
    preferred = !enabled
    change(preferred)
    if (preferred) monitor(true)
    try { storage?.setItem(key, preferred ? 'on' : 'off') }
    catch { storage = null } // Keep the in-page choice if writes are blocked.
  })
  // An opt-in in another tab must not make a running, muted patch audible
  // here until the player interacts. Open the gate before the first note.
  function interact(event) {
    if (!enabled || audible || !event.isTrusted || button.contains(event.target)) return
    if (event.key === 'Tab' || event.metaKey || event.ctrlKey || event.altKey || event.target.closest?.('a')) return
    monitor(true)
  }
  for (const type of ['pointerdown','keydown','click']) window.addEventListener(type, interact, true)
  window.addEventListener('storage', event => {
    if (event.storageArea && event.storageArea !== storage) return
    if (event.key !== key && event.key !== null) return
    preferred = event.newValue === 'on'
    if (!hidden) change(preferred)
  })
  window.addEventListener('pagehide', () => {
    hidden = true
    change(false)
  })
  window.addEventListener('pageshow', restore)
  window.labSound = { output, media, get enabled() { return enabled } }
  restore()
})()
