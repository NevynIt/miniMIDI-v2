// The last gain is independent of performance state, live routing and export.
// Only the header button may open it. Never restore permission from a patch.
function createMonitor({ start, stop, error } = {}) {
  const button = document.querySelector('header [data-sound]')
  const scheduled = new Set()
  let audio, gate, enabled = false, change = 0

  function label() {
    button.setAttribute('aria-pressed', String(enabled))
    button.textContent = enabled ? 'Mute sound' : 'Enable sound'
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
    enabled = false
    if (gate) gate.gain.value = 0
    clear()
    label()
    stop?.()
  }
  async function enable() {
    const id = ++change
    try {
      const ac = context()
      enabled = true
      label()
      await ac.resume()
      if (id !== change) return
      gate.gain.value = 1
      await start?.()
    } catch (e) {
      if (id !== change) return
      mute()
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
  label()
  button.onclick = () => enabled ? mute() : enable()
  window.addEventListener('pagehide', mute)
  return {
    context, play, clear, mute,
    get output() { return gate },
    get enabled() { return enabled },
    get time() { return audio?.currentTime || 0 }
  }
}
