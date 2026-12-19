import { attack } from './ports.js'
import { pitches, names } from './phrase.js'

export function synth(_send, error) {
  const button = document.querySelector('#audio')
  const volume = document.querySelector('#volume')
  const canvas = document.querySelector('#wave')
  const pen = canvas.getContext('2d')
  const samples = new Float32Array(512)
  const voices = []
  let audio, master, analyser, enabled = false

  function start(voice) {
    if (!enabled) return
    const osc = audio.createOscillator()
    const envelope = audio.createGain()
    const now = audio.currentTime
    osc.type = 'triangle'
    osc.frequency.value = 440 * 2 ** ((voice.key - 69) / 12)
    envelope.gain.setValueAtTime(0, now)
    envelope.gain.linearRampToValueAtTime(0.035 * voice.velocity / 127, now + 0.008)
    osc.connect(envelope).connect(master)
    osc.start()
    voice.stop = () => {
      const t = audio.currentTime
      envelope.gain.cancelAndHoldAtTime(t)
      envelope.gain.linearRampToValueAtTime(0, t + 0.025)
      osc.stop(t + 0.03)
      voice.stop = null
    }
  }

  function paint() {
    document.querySelector('#voices').textContent = voices.length + (voices.length === 1 ? ' voice' : ' voices')
    document.querySelector('#sounding').textContent = voices.map(v => names[pitches.indexOf(v.key)] ?? v.key).join('  ')
    button.textContent = enabled ? 'Mute sound' : 'Enable sound'
    button.setAttribute('aria-pressed', enabled)
    document.querySelector('#render').textContent = enabled ?
      'Triangle · ' + (audio.sampleRate / 1000) + ' kHz · local' : 'Sound off · MIDI still active'
  }

  function draw() {
    if (enabled) analyser.getFloatTimeDomainData(samples)
    else samples.fill(0)
    const { width, height } = canvas
    pen.clearRect(0, 0, width, height)
    pen.beginPath()
    for (let i = 0; i < samples.length; i++) {
      pen.lineTo(i * width / (samples.length - 1), height / 2 - samples[i] * height * 8)
    }
    pen.lineWidth = 2
    pen.strokeStyle = '#adacff'
    pen.stroke()
    if (enabled) requestAnimationFrame(draw)
  }
  draw()

  button.onclick = async () => {
    if (enabled) {
      enabled = false
      voices.forEach(v => v.stop?.())
    } else {
      try {
        if (!audio) {
          audio = new AudioContext()
          master = audio.createGain()
          master.gain.value = volume.valueAsNumber / 100
          analyser = audio.createAnalyser()
          analyser.fftSize = samples.length
          master.connect(analyser).connect(audio.destination)
        }
        await audio.resume()
        enabled = true
        voices.forEach(start)
        draw()
      } catch {
        error('Local audio unavailable. MIDI and feedback still work.')
      }
    }
    paint()
  }
  volume.oninput = () => master?.gain.setTargetAtTime(volume.valueAsNumber / 100, audio.currentTime, 0.01)

  return {
    midi({ bytes, due, via }) {
      const [status, key, velocity] = bytes
      const on = attack(bytes)
      const channel = status & 15
      if (on) {
        if (voices.length >= 24) {
          error('24 voices held. Cut feedback or use Panic.')
          return
        }
        const voice = { key, channel, velocity, via }
        voices.push(voice)
        start(voice)
      } else {
        const index = voices.findIndex(v => v.key === key && v.channel === channel && String(v.via) === String(via))
        if (index >= 0) voices.splice(index, 1)[0].stop?.()
      }
      paint()
      const pad = pitches.indexOf(key)
      const lit = voices.some(v => v.key === key && String(v.via) === String(via))
      if (pad !== -1) return { bytes: [0x96, pad, lit ? 0x15 : 0], due }
    },
    update(live, ready) {
      for (let i = voices.length - 1; i >= 0; i--) {
        if (!ready || !voices[i].via.every(gen => live.has(gen))) voices.splice(i, 1)[0].stop?.()
      }
      paint()
    },
  }
}
