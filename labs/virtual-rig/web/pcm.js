// The two timeline views each own a complete five-second PCM16 render.
// Play a copy at its original pitch, independent of the inspection zoom.
export function pcmPreview(read) {
  const button = document.querySelector('#preview')
  const status = document.querySelector('#soundStatus')
  let session, source
  function stop() {
    if (source) {
      source.onended = null
      source.stop()
      source.disconnect()
      source = undefined
    }
    status.textContent = ''
  }
  function play() {
    stop()
    if (!session) return
    const {samples, stride=1, channel=0, name} = read()
    const {context,output} = session
    const buffer = context.createBuffer(1,samples.length / stride,48000)
    const lane = buffer.getChannelData(0)
    let first = -1, peak = 0
    for (let i=0; i<lane.length; ++i) {
      const sample = samples[i*stride+channel]
      if (sample && first<0) first = i
      peak = Math.max(peak,Math.abs(sample))
      lane[i] = sample / 32768
    }
    if (!peak) {
      status.textContent = name+' is silent in this run.'
      return
    }
    // Leave 50 ms of pre-roll. Keep every subsequent gap and fault intact.
    output.gain.value = Math.min(3, .15*32768/peak)
    source = context.createBufferSource()
    source.buffer = buffer
    source.connect(output)
    source.onended = () => {
      source.disconnect()
      source = undefined
      status.textContent = ''
    }
    source.start(0,Math.max(0,first - 2400)/48000)
    status.textContent = 'Playing '+name
  }
  button.onclick = () => session ? play() : sound.activate()
  const sound = soundToggle({
    hide:true,
    // Inspecting a waveform must never start its five-second take.
    wake:()=>false,
    changed(on) { button.disabled = !on },
    start(active) {
      session = active
      play()
    },
    stop() {
      stop()
      session = undefined
    },
    warn(text) { status.textContent = text }
  })
  document.querySelector('[data-sound]').disabled = false
  return {play, stop, mute:sound.mute}
}
