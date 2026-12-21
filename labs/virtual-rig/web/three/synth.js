import { soundToggle } from './sound.js'
import { attack, clock } from './ports.js'
import { pitches, names, phrase, scheduled } from './phrase.js'

// The three tabs share a timbre. The two senders preview their own real
// output events locally, without adding a cable or generating feedback.
export function synth(error) {
  const preview = document.querySelector('#preview')
  const pending = new Map()
  const volume = document.querySelector('#volume')
  const canvas = document.querySelector('#wave')
  const pen = canvas?.getContext('2d')
  const samples = new Float32Array(512)
  const voices = []
  let audio, master, analyser, drawing, available = false

  function start(voice) {
    if (!audio) return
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

  function paint(enabled = sound.enabled) {
    if (!canvas) return
    document.querySelector('#voices').textContent = voices.length + (voices.length === 1 ? ' voice' : ' voices')
    document.querySelector('#sounding').textContent = voices.map(v => names[pitches.indexOf(v.key)] ?? v.key).join('  ')
    document.querySelector('#render').textContent = audio ?
      'Triangle · ' + (audio.sampleRate / 1000) + ' kHz · local' : (enabled ? 'Ready to play' : 'Sound off · MIDI still active')
  }

  function draw() {
    if (!canvas) return
    if (audio) analyser.getFloatTimeDomainData(samples)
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
    if (audio) drawing = requestAnimationFrame(draw)
  }
  draw()

  function clear(test) {
    for (const [timer,via] of pending) if (test(via)) {
      clearTimeout(timer)
      pending.delete(timer)
    }
    for (let i=voices.length-1; i>=0; --i)
      if (test(voices[i].via)) voices.splice(i,1)[0].stop?.()
  }
  const sound = soundToggle({
    warn:error,
    changed(on) {
      if (preview) preview.disabled = !on || !available
      paint(on)
    },
    start({context,output}) {
      audio = context
      master = audio.createGain()
      master.gain.value = volume ? volume.valueAsNumber / 100 : .6
      if (canvas) {
        analyser = audio.createAnalyser()
        analyser.fftSize = samples.length
        master.connect(analyser).connect(output)
      } else master.connect(output)
      voices.forEach(start)
      draw()
      paint()
    },
    stop() {
      cancelAnimationFrame(drawing)
      clear(via=>!canvas || !via.length)
      voices.forEach(v=>v.stop?.())
      audio = master = analyser = undefined
      draw()
      paint()
    }
  })
  if (volume) volume.oninput = () => master?.gain.setTargetAtTime(volume.valueAsNumber / 100, audio.currentTime, .01)
  if (preview) preview.onclick = () => {
    clear(via=>!via.length)
    monitor.preview(scheduled(phrase, clock()+30))
  }

  const monitor = {
    preview(events,via=[]) {
      if (!sound.active) return
      for (const {bytes,due} of events) {
        const timer = setTimeout(()=>{
          pending.delete(timer)
          monitor.midi({bytes,due,via})
        },Math.max(0,due-clock()))
        pending.set(timer,via)
      }
    },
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
      clear(via=>!ready || !via.every(gen=>live.has(gen)))
      available = ready
      if (preview) preview.disabled = !sound.enabled || !ready
      paint()
    },
  }
  return monitor
}
