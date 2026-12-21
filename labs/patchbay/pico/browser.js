// Dropped into the shared Night Ferry controls by tools/ferry.py.
// In this edition both MIDI output ports are note monitors. No device APIs.
function describe(s) {
  if (!s) {
    $('play').disabled = false
    buttons('#keys button').forEach(el => { el.disabled = false })
  }
  $('state').textContent = s?.ferry[2] ? 'Playing locally' : 'Ready'
  $('state').className = s ? 'live' : ''
  $('listen').disabled = !s
  const notes = (n) => {
    if (!n) return '–'
    const p = n & 127
    return (
      ['C', 'C♯', 'D', 'D♯', 'E', 'F', 'F♯', 'G', 'G♯', 'A', 'A♯', 'B'][p % 12] +
      (((p / 12) | 0) - 1) +
      ' × ' +
      (n >>> 8)
    )
  }
  $('stats').textContent = s
    ? 'MIDI A   ' + notes(s.notes[0]) + '   ·   MIDI B   ' + notes(s.notes[1])
    : 'Fixed16 · 48 kHz'
}

class FerryAudio {
  constructor(module, emit) {
    this.emit = emit
    const x = (this.x = new WebAssembly.Instance(module).exports)
    x._initialize()
    if (!x.ferry_init()) throw Error('Patchbay failed to initialise')
    const mem = x.memory.buffer
    this.inlet = new Int16Array(mem, x.ferry_in(), 128)
    this.output = new Int16Array(mem, x.ferry_out(), 128)
    this.line = new Uint8Array(mem, x.ferry_line(), 80)
    this.view = new Uint8Array(mem, x.ferry_status(), 480)
    this.ticks = 0
    // The board starts its tour on boot. In a browser wait for Play.
    this.receive('halt')
  }
  receive(line) {
    if (line.length >= 80) return
    for (let i = 0; i < line.length; ++i) this.line[i] = line.charCodeAt(i)
    this.line[line.length] = 0
    if (!this.x.ferry_command()) this.emit({ error: 'Could not apply ' + line })
  }
  process(l, r, left, right) {
    for (let at = 0; at < left.length; at += 64) {
      for (let i = 0; i < 64; i++) {
        this.inlet[i * 2] = l ? Math.max(-32768, Math.min(32767, Math.round(l[at + i] * 32768))) : 0
        this.inlet[i * 2 + 1] = r ? Math.max(-32768, Math.min(32767, Math.round(r[at + i] * 32768))) : 0
      }
      if (!this.x.ferry_tick()) {
        left.fill(0)
        right.fill(0)
        return
      }
      for (let i = 0; i < 64; i++) {
        left[at + i] = this.output[i * 2] / 32768
        right[at + i] = this.output[i * 2 + 1] / 32768
      }
      if (this.ticks++ % 48 === 0) {
        this.x.ferry_status()
        const status = JSON.parse(String.fromCharCode(...this.view.subarray(0, this.view.indexOf(0))))
        status.notes = [this.x.ferry_notes(0), this.x.ferry_notes(1)]
        this.emit(status)
      }
    }
  }
}
function processor() {
  class FerryNode extends AudioWorkletProcessor {
    constructor(opts) {
      super()
      this.engine = new FerryAudio(opts.processorOptions.module, (msg) => this.port.postMessage(msg))
      this.port.onmessage = (e) => this.engine.receive(e.data)
    }
    process(inputs, outputs) {
      this.engine.process(inputs[0][0], inputs[0][1], outputs[0][0], outputs[0][1])
      return true
    }
  }
  registerProcessor('night-ferry', FerryNode)
}
let context, player, loop, starting
const monitor = createMonitor({ start: prepare, error: report })
function prepare() {
  return starting ??= startFerry().finally(() => { starting = null })
}
// Play and the sound toggle are independent. Watch the tour silently if desired.
const togglePlay = $('play').onclick
$('play').onclick = async () => {
  if (live) return togglePlay()
  $('play').disabled = true
  try {
    await prepare()
    send('start')
  } catch (e) {
    report(e.message)
  }
}
const file = $('file')
function send(cmd) {
  if (link) link(cmd)
  // The first interaction can be a key, before the worklet is ready.
  else if (cmd.startsWith('key ')) prepare().then(() => link?.(cmd)).catch(e => report(e.message))
}
function stopLoop() {
  if (loop) {
    loop.stop()
    loop.disconnect()
    loop = null
  }
  $('monitor').hidden = true
  file.value = ''
}
function stopAudio() {
  monitor.mute()
}
function resetPlayer() {
  releaseAll()
  edits.clear()
  changing = false
  stopLoop()
  link = null
  if (player) {
    player.disconnect()
    player = null
  }
  context = null
  update(null)
}
async function startFerry() {
  if (player) return
  try {
    const ac = (context = monitor.context())
    await ac.resume()
    const module = await WebAssembly.compile(Uint8Array.from(atob('FERRY_WASM'), (c) => c.charCodeAt(0)))
    const show = (s) => {
      if (ac === context) s.error ? report(s.error) : update(s)
    }
    if (ac.audioWorklet) {
      const worklet = FerryAudio.toString() + '\n(' + processor.toString() + ')()'
      await ac.audioWorklet.addModule('data:text/javascript,' + encodeURIComponent(worklet))
      player = new AudioWorkletNode(ac, 'night-ferry', {
        numberOfInputs: 1,
        numberOfOutputs: 1,
        channelCount: 2,
        channelCountMode: 'explicit',
        channelInterpretation: 'discrete',
        outputChannelCount: [2],
        processorOptions: { module },
      })
      player.port.onmessage = (e) => show(e.data)
      player.onprocessorerror = () => {
        if (ac === context) {
          monitor.mute()
          resetPlayer()
          report('Audio interrupted. Press Play to try again.')
        }
      }
      link = (line) => player.port.postMessage(line)
    } else {
      const engine = new FerryAudio(module, show)
      player = ac.createScriptProcessor(1024, 2, 2)
      player.channelInterpretation = 'discrete'
      player.onaudioprocess = ({ inputBuffer: i, outputBuffer: o }) =>
        engine.process(i.getChannelData(0), i.getChannelData(1), o.getChannelData(0), o.getChannelData(1))
      link = (line) => engine.receive(line)
    }
    const gain = ac.createGain()
    gain.gain.value = 0.7
    player.connect(gain).connect(monitor.output)
  } catch (e) {
    resetPlayer()
    throw e
  }
}
$('listen').onclick = () => file.click()
$('remove').onclick = stopLoop
file.onchange = async () => {
  const pick = file.files[0],
    ac = context
  if (!pick || !ac) return
  if (pick.size > 16 * 1024 * 1024) {
    file.value = ''
    return report('Choose a short audio file under 16 MB.')
  }
  try {
    const data = await ac.decodeAudioData(await pick.arrayBuffer())
    if (ac !== context || file.files[0] !== pick) return
    stopLoop()
    loop = ac.createBufferSource()
    loop.buffer = data
    loop.loop = true
    loop.connect(player)
    loop.start()
    $('filename').textContent = pick.name
    $('monitor').hidden = false
    report('Route Playback L or R in the sound grid to hear your loop.')
  } catch {
    report('Choose a file your browser can play.')
  }
}
