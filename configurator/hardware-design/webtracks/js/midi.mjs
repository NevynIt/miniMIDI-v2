// The linked console has exactly one direction. An incoming MIDI note
// cannot be sent back out by the destination's original synth.
import { room, cable } from '../../controllers/link.mjs'
const drums = [60, 62, 64, 65]
const value = (n) => Math.max(0, Math.min(127, Math.round(n)))
export function attachMidi(app) {
  if (!room) return
  const player = location.search === '?player'
  const state = document.getElementById('connection')
  const { engine, synthTracks } = app
  document.getElementById('mode').textContent = player ? 'Player · MIDI in' : 'Controller · MIDI out'
  state.textContent = 'Connecting…'
  function receive([s, n, v]) {
    if (!player) return
    const ch = s & 15,
      on = (s & 240) === 144 && v
    const t = synthTracks[ch]
    if (engine.ctx.state !== 'running') state.textContent = 'Click to enable audio'
    else state.textContent = 'Ch ' + (ch + 1) + ' · ' + n + ' · ' + v
    if ((s & 240) === 176) {
      if (n === 120 || n === 123) t?.allNotesOff()
      else if (n >= 80 && n <= 87) t?.setMacro(n - 80, v)
    } else if (ch === 9 && on && drums.includes(n)) app.drums.play(drums.indexOf(n), engine.now(), v)
    else if (on) t?.noteOn(engine.now(), n, v)
    else t?.noteOff(n)
  }
  const link = cable(room, false, receive, (on, text) => {
    state.textContent =
      on && player && engine.ctx.state !== 'running' ? 'Connected · click to enable audio' : text
    if (!on && player) for (const t of synthTracks) t.allNotesOff()
  })
  if (player) {
    engine.ctx.addEventListener('statechange', () => {
      if (engine.ctx.state === 'running' && state.textContent.includes('enable audio'))
        state.textContent = 'Connected'
    })
    return
  }
  function note(ch, time, n, v, duration = null) {
    if (n < 0 || n > 127 || !Number.isFinite(n)) return
    const ms = time == null ? 0 : (time - engine.now()) * 1000
    link.send([(v ? 144 : 128) + ch, value(n), value(v)], 0, ms)
    if (duration != null && v) link.send([128 + ch, value(n), 0], 0, ms + duration * 1000)
  }
  engine.tx = {
    note,
    drum: (i, t, v) => note(9, t, drums[i], v, 0.06),
    cc: (ch, i, v) => link.send([176 + ch, 80 + i, value(v)]),
    cancel: link.cancel,
  }
}
