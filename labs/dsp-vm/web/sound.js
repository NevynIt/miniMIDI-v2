// One local monitor gate. The VM, recording, MIDI routing and WAV exports keep running.
(() => {
  const button = document.getElementById('soundToggle')
  const hint = document.getElementById('soundHint')
  const buses = new Map()
  // Include paused players and even a play() whose first event is still queued.
  // Weak references let edits replace short-lived players without retaining their WAVs.
  const players = new Set()
  const gated = new WeakSet()
  let enabled = false, hintTimer
  function remind() {
    if (enabled || !hint.hidden) return
    hint.hidden = false
    clearTimeout(hintTimer)
    hintTimer = setTimeout(() => { hint.hidden = true }, 2700)
  }
  function output(context) {
    if (buses.has(context)) return buses.get(context)
    const bus = context.createGain()
    bus.gain.value = +enabled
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
    if (!enabled && !player.muted) {
      gated.add(player)
      player.muted = true
    } else if (enabled && gated.delete(player)) player.muted = false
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
  function change(on) {
    enabled = on
    for (const [ctx,bus] of buses) {
      if (ctx.state === 'closed') buses.delete(ctx)
      else bus.gain.value = +on
    }
    for (const ref of players) {
      const player = ref.deref()
      if (player) sync(player)
      else players.delete(ref)
    }
    hint.hidden = true
    button.setAttribute('aria-pressed',String(on))
    button.lastChild.textContent = on ? 'Mute sound' : 'Enable sound'
    button.dispatchEvent(new Event('soundchange'))
  }
  // Space belongs to the focused button even on instruments with a sustain shortcut.
  for (const name of ['keydown','keyup']) button.addEventListener(name, e => {
    if (e.code === 'Space') e.stopPropagation()
  })
  button.addEventListener('click', () => change(!enabled))
  window.addEventListener('pagehide', () => change(false))
  window.labSound = { output, media, get enabled() { return enabled } }
})()
