// The preference is shared across Labs. Each page opens its own output only
// on a user gesture, independently of performance state, drafts and export.
function createMonitor({ start, stop, error } = {}) {
  const button = document.querySelector('header [data-sound]')
  const key = 'minimidi.sound'
  const scheduled = new Set()
  let preferred = false, unsaved = false
  let audio, gate, enabled = false, starting = false, change = 0

  function preference(on) {
    preferred = on
    if (!on) mute()
    button.setAttribute('aria-pressed', String(on))
    button.textContent = on ? 'Mute sound' : 'Enable sound'
  }
  function restore() {
    if (unsaved) return
    let value
    try {
      value = localStorage.getItem(key)
    } catch {
      // Keep the current page's choice when storage is blocked.
      return
    }
    preference(value === 'on')
  }
  function context() {
    if (!audio) {
      audio = new AudioContext({ sampleRate: 48000, latencyHint: 'interactive' })
      gate = audio.createGain()
      gate.gain.value = 0
      gate.connect(audio.destination)
    }
    return audio
  }
  function clear() {
    for (const source of scheduled) {
      source.stop()
      source.disconnect()
    }
    scheduled.clear()
  }
  function mute() {
    ++change
    enabled = starting = false
    if (gate) gate.gain.value = 0
    clear()
    stop?.()
  }
  async function enable() {
    if (!preferred || enabled || starting) return
    const id = ++change
    starting = true
    try {
      const ac = context()
      if (ac.state !== 'running') await ac.resume()
      if (id !== change) return
      starting = false
      enabled = true
      gate.gain.value = 1
      await start?.()
    } catch (e) {
      if (id !== change) return
      preference(false)
      error?.('Could not enable sound. ' + e.message)
    }
  }
  // PCM comes from each page's own render at the engine rate. Never play a
  // stale block after mute, even if its scheduled start is still in the future.
  function play(pcm, when = 0, offset = 0) {
    if (!enabled || offset >= pcm.length / 48000) return
    const buffer = audio.createBuffer(1, pcm.length, 48000)
    const samples = buffer.getChannelData(0)
    for (let i = 0; i < pcm.length; i++) samples[i] = pcm[i] / 32768
    const source = audio.createBufferSource()
    source.buffer = buffer
    source.connect(gate)
    source.onended = () => scheduled.delete(source)
    scheduled.add(source)
    source.start(when, offset)
  }
  button.onclick = () => {
    preference(!preferred)
    try {
      localStorage.setItem(key, preferred ? 'on' : 'off')
      unsaved = false
    } catch {
      unsaved = true
    }
    if (preferred) enable()
  }
  function interact(event) {
    if (!preferred || enabled || !event.isTrusted) return
    if (event.type === 'keydown') {
      if (event.ctrlKey || event.altKey || event.metaKey || event.repeat) return
      if (event.key.length !== 1 && event.key !== 'Enter') return
    }
    if (event.type !== 'keydown' || event.key === 'Enter' || event.key === ' ') {
      if (event.target.closest?.('[data-sound],a')) return
    }
    enable()
  }
  // Capture before the first note or Play handler, including keyboard shortcuts.
  for (const type of ['pointerdown', 'keydown', 'click'])
    window.addEventListener(type, interact, true)
  window.addEventListener('storage', event => {
    if (event.key !== key && event.key !== null) return
    try {
      if (event.storageArea && event.storageArea !== localStorage) return
    } catch { return }
    unsaved = false
    preference(event.key === key && event.newValue === 'on')
  })
  restore()
  window.addEventListener('pageshow', restore)
  window.addEventListener('pagehide', mute)
  return {
    context, play, clear, mute,
    get output() { return gate },
    get enabled() { return enabled },
    get time() { return audio?.currentTime || 0 }
  }
}
