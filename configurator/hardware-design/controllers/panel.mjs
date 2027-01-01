import { cable, room } from './link.mjs'
import { standard } from '../transfer.mjs'
const $ = (id) => document.getElementById(id)
const mpk = new URLSearchParams(location.search).get('model') === 'mpkMini3'
const device = $('apc')
document.title = $('model').textContent = mpk ? 'MPK mini mk3 · MIDI' : 'APC Key 25 mk2'
const script = document.createElement('script')
script.src = new URL('../apc-key-25.js', standard)
document.head.append(script)
await customElements.whenDefined('apc-key-25')
const link =
  room &&
  cable(
    room,
    false,
    (bytes, port) => {
      if (!mpk) device.receive(port, bytes)
    },
    (on, message) => {
      $('connection').textContent = message
      if (!on) device.releaseAll()
    },
  )
device.addEventListener('midioutput', ({ detail: { bytes, cable } }) => {
  if (!mpk || cable === 0) link?.send(bytes, cable)
})
if (mpk) {
  // Reuse the stock 25-key keybed, including multitouch, octave and typing.
  const style = document.createElement('style')
  style.textContent = '.top{display:none}.deck{border-radius:0 0 6px 6px}.keybed{margin-top:0}'
  device.shadowRoot.append(style)
  $('mpk').hidden = false
  device.velocity = 100
  $('velocity').oninput = (e) => (device.velocity = +e.target.value)
  let bank = 0
  const banks = [...$('bank').querySelectorAll('button')]
  const notes = [36, 38, 42, 46, 41, 43, 45, 49, 48, 50, 51, 53, 55, 57, 59, 61]
  const pads = [4, 5, 6, 7, 0, 1, 2, 3].map((i) => {
    const pad = document.createElement('button')
    $('pads').append(pad)
    let held
    const down = (v) => {
      if (held !== undefined) return
      held = notes[bank + i]
      pad.classList.add('hit')
      link?.send([153, held, v])
    }
    function up() {
      if (held !== undefined) link?.send([137, held, 0])
      held = undefined
      pad.classList.remove('hit')
    }
    pad.onpointerdown = (e) => {
      pad.setPointerCapture(e.pointerId)
      down(
        e.pointerType !== 'mouse' && e.pressure > 0 && e.pressure !== 0.5
          ? Math.max(1, Math.round(127 * e.pressure))
          : device.velocity,
      )
    }
    pad.onlostpointercapture = pad.onpointercancel = pad.onpointerup = pad.onblur = up
    window.addEventListener('blur', up)
    pad.onkeydown = (e) => {
      if (['Space', 'Enter'].includes(e.code)) down(device.velocity)
    }
    pad.onkeyup = up
    return () => {
      pad.textContent = bank + i + 1
      pad.title = 'Ch 10 · Note ' + notes[bank + i]
    }
  })
  banks.forEach(
    (b, i) =>
      (b.onclick = () => {
        bank = i * 8
        for (const k of banks) k.setAttribute('aria-pressed', String(k === b))
        for (const update of pads) update()
      }),
  )
  banks[0].click()
  for (let i = 70; i <= 77; i++) {
    const label = document.createElement('label')
    const slider = document.createElement('input')
    slider.type = 'range'
    slider.max = 127
    slider.oninput = () => link?.send([176, i, +slider.value])
    label.append('CC ' + i, slider)
    $('knobs').append(label)
  }
}
