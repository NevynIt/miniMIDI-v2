import { attack, clock } from './ports.js'
import { phrase, pitches, scheduled } from './phrase.js'

export function sequencer(send) {
  const roll = document.querySelector('#roll')
  const take = document.querySelector('#take')
  const record = document.querySelector('#record')
  const restore = document.querySelector('#restore')
  const replay = document.querySelector('#replay')
  let events = phrase
  let recording = false
  let ready
  let start
  let head
  let received = 0

  function paint() {
    const end = Math.max(2000, (events.at(-1)?.offset ?? 0) + 100)
    let svg = ''
    for (let i = 0; i < 16; i++) {
      svg += '<path d="M' + (i * 50) + ' 0v108" stroke-width="' + (i % 4 ? 1 : 2) + '"/>'
    }
    const active = new Map()
    function bar(key, at, until) {
      const row = pitches.indexOf(key)
      if (row === -1) return
      const x = at * 800 / end
      const w = Math.max(2, (until - at) * 800 / end - 2)
      svg += '<rect x="' + x + '" y="' + (94 - row * 13) + '" width="' + w + '" height="10" rx="3"/>'
    }
    for (const { bytes, offset } of events) {
      const key = bytes[1]
      if (!active.has(key)) active.set(key, [])
      if (attack(bytes)) active.get(key).push(offset)
      else if (active.get(key).length) bar(key, active.get(key).shift(), offset)
    }
    for (const [key, starts] of active) for (const at of starts) bar(key, at, end)
    roll.innerHTML = svg + '<line x1="0" x2="0" y1="0" y2="108"/>'
    take.textContent = (recording ? 'Recording' : events === phrase ? 'Demo phrase' : 'Your take') +
      ' · ' + events.length + ' MIDI events'
    record.setAttribute('aria-pressed', recording)
    record.textContent = recording ? 'Finish' : 'Record'
    replay.disabled = !ready || recording || !events.length
    restore.disabled = recording
    record.disabled = !ready
  }

  record.onclick = () => {
    if (!recording) {
      events = []
      start = undefined
    }
    recording = !recording
    paint()
  }
  restore.onclick = () => {
    events = phrase
    paint()
  }
  replay.onclick = () => {
    send(scheduled(events, clock() + 50))
    head?.cancel()
    head = roll.querySelector('line').animate(
      [{ transform: 'translateX(0)' }, { transform: 'translateX(800px)' }],
      { duration: Math.max(2000, events.at(-1).offset + 100), delay: 50 })
  }

  return {
    midi({ bytes, due, stamp, from }) {
      document.querySelector('#thru').textContent = ++received + ' through'
      if (recording) {
        start ??= stamp
        if (stamp - start <= 29000) events.push({ bytes, offset: stamp - start })
        if (events.length === 256 || stamp - start > 29000) recording = false
        paint()
      }
      // A deliberately patched Play → Capture return repeats at an eighth-second delay.
      return { bytes, due: from === 'play' ? Math.max(clock(), due) + 125 : due }
    },
    update(_live, enabled) {
      if (ready === enabled) return
      ready = enabled
      if (!ready) {
        recording = false
        head?.cancel()
      }
      paint()
    },
  }
}
