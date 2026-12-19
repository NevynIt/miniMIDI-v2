import { clock } from './ports.js'
import { names, note, phrase, pitches, scheduled } from './phrase.js'

export function controller(send) {
  const keys = document.querySelector('#keys')
  const chord = document.querySelector('#chord')
  const play = document.querySelector('#phrase')
  const shortcuts = 'asdfghjk'
  const held = new Map()
  const lights = new Map()
  let latched = false

  const pads = pitches.map((key, index) => {
    const pad = document.createElement('button')
    pad.innerHTML = '<i></i><b>' + names[index] + '</b><kbd>' + shortcuts[index].toUpperCase() + '</kbd>'
    pad.setAttribute('aria-label', names[index])
    pad.onpointerdown = e => {
      if (e.button !== 0) return
      pad.setPointerCapture(e.pointerId)
      press(e.pointerId, key)
    }
    pad.onlostpointercapture = e => release(e.pointerId)
    pad.onpointerup = pad.onpointercancel = e => release(e.pointerId)
    // Keyboard or assistive activation without a pointer.
    pad.onclick = e => {
      if (!e.detail && !e.pointerType) {
        const due = clock()
        send([{ bytes: note(key, true), due }, { bytes: note(key, false), due: due + 180 }])
      }
    }
    keys.append(pad)
    return pad
  })

  function press(id, key) {
    if (held.has(id) || play.disabled) return
    held.set(id, key)
    send([{ bytes: note(key, true), due: clock() }])
    paint()
  }

  function release(id) {
    if (!held.has(id)) return
    send([{ bytes: note(held.get(id), false), due: clock() }])
    held.delete(id)
    paint()
  }

  window.addEventListener('keydown', e => {
    const i = shortcuts.indexOf(e.key.toLowerCase())
    if (i !== -1 && !e.repeat && !e.altKey && !e.metaKey && !e.ctrlKey) press(e.code, pitches[i])
  })
  window.addEventListener('keyup', e => release(e.code))
  window.addEventListener('blur', () => { for (const id of held.keys()) release(id) })

  chord.onclick = () => {
    latched = !latched
    const due = clock()
    send([60, 64, 67].map(key => ({ bytes: note(key, latched), due })))
    paint()
  }
  play.onclick = () => send(scheduled(phrase, clock() + 50))

  function paint() {
    const down = new Set(held.values())
    if (latched) [60, 64, 67].forEach(key => down.add(key))
    const lit = new Set([...lights.values()].map(light => light.pad))
    pads.forEach((pad, i) => {
      pad.setAttribute('aria-pressed', down.has(pitches[i]))
      pad.classList.toggle('lit', lit.has(i))
      pad.setAttribute('aria-label', names[i] + (lit.has(i) ? ' · light on' : ''))
    })
    chord.setAttribute('aria-pressed', latched)
    chord.textContent = latched ? 'Release chord' : 'Hold chord'
    document.querySelector('#feedback').textContent = lit.size + (lit.size === 1 ? ' light' : ' lights') + ' returned'
  }

  return {
    midi({ bytes: [, pad, value], via }) {
      if (pad >= pads.length) return
      const id = via.join('/') + ':' + pad
      if (value) lights.set(id, { pad, via })
      else lights.delete(id)
      paint()
    },
    update(live, ready) {
      for (const [id, light] of lights) {
        if (!light.via.every(gen => live.has(gen))) lights.delete(id)
      }
      if (!ready) {
        held.clear()
        latched = false
        lights.clear()
      }
      for (const button of [play, chord, ...pads]) button.disabled = !ready
      paint()
    },
  }
}
