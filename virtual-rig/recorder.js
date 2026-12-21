// Stereo PCM from the mixer, after pan, sends and master. No media devices.
function wav(chunks, frames) {
  const header = new DataView(new ArrayBuffer(44))
  const tag = (at, s) => [...s].forEach((ch,i)=>header.setUint8(at+i,ch.charCodeAt(0)))
  tag(0,'RIFF')
  header.setUint32(4,36+frames*4,true)
  tag(8,'WAVEfmt ')
  header.setUint32(16,16,true)
  header.setUint16(20,1,true)
  header.setUint16(22,2,true)
  header.setUint32(24,48000,true)
  header.setUint32(28,192000,true)
  header.setUint16(32,4,true)
  header.setUint16(34,16,true)
  tag(36,'data')
  header.setUint32(40,frames*4,true)
  return new Blob([header,...chunks],{type:'audio/wav'})
}

export function createRecorder(port) {
  const panel = document.createElement('div')
  panel.className = 'recorder'
  panel.innerHTML = '<button id="recordMix" disabled>● Record mix</button><span></span><a id="take" download="miniMIDI-mix.wav" hidden>Save WAV ↓</a>'
  const [button,status,save] = panel.children
  let chunks = null, frames = 0, url
  function finish() {
    button.textContent = '● Record mix'
    if (frames) {
      if (url) URL.revokeObjectURL(url)
      save.href = url = URL.createObjectURL(wav(chunks,frames))
      save.hidden = false
      save.textContent = 'Save WAV · ' + (frames / 48000).toFixed(1) + ' s ↓'
    }
    chunks = null
    frames = 0
  }
  function enable(active) {
    button.disabled = !active
    if (!chunks) status.textContent = active ? 'Stereo · 48 kHz · up to 2 min' : 'Monitor the rig in this tab to record the stereo master.'
  }
  button.onclick = () => {
    if (chunks) {
      button.disabled = true
      port().postMessage({type:'record',start:false})
    } else {
      chunks = []
      status.textContent = 'Recording'
      button.textContent = '■ Stop recording'
      port().postMessage({type:'record',start:true})
    }
  }
  return {
    panel, enable,
    receive({samples,done}) {
      if (!chunks) return
      chunks.push(samples)
      frames += samples.length/2
      status.textContent = 'Recording · ' + (frames / 48000).toFixed(1) + ' s'
      if (done) { finish(); enable(true) }
    },
    detach() {
      if (chunks) finish()
      enable(false)
    }
  }
}
