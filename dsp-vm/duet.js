import { noteOn, noteOff, cc } from './machine.js'

// Reuse the two editable examples. Route their notes to different buses,
// leaving Pulse on B2 to modulate all six Glass voices.
export function duet(glass, pluck) {
  return [
    glass.replace(/^@instrument .*/, '@instrument Keys 6 b3 0 oldest 1 0'),
    pluck
      .replace(/^@instrument .*/, '@instrument Wire 4 b4 0 oldest 2 0')
      .replace('@part Pluck Keys', '@part Pluck Wire')
      .replace('.shared notes b3', '.shared notes b4'),
  ]
}

// 112.5 bpm at the Studio clock of 48 kHz. Each eighth is 100 audio blocks.
export function performanceEvents() {
  const score = new Map()
  function at(i, e) {
    if (!score.has(i)) score.set(i, [])
    score.get(i).push(e)
  }
  function play(start, duration, ch, key, velocity) {
    at(start, noteOn(key, velocity, 1, ch))
    at(start + duration, noteOff(key, 1, ch))
  }
  const chords = [
    [41, 48, 57, 60, 64, 67],
    [45, 52, 55, 60, 64, 71],
    [38, 45, 53, 60, 64, 69],
    [43, 50, 53, 59, 62, 69],
  ]
  const lead = [
    [72, 76, 79, 83, 81, 79, 76, 72],
    [71, 72, 76, 79, 83, 84, 83, 79],
    [77, 76, 74, 69, 72, 76, 79, 81],
    [79, 74, 71, 69, 67, 71, 72, 0],
  ]
  at(0, cc(73, 84, 1, 1))
  at(0, cc(72, 73, 1, 1))
  at(0, cc(71, 83, 1, 2))
  for (let bar = 0; bar < 4; bar++) {
    const start = bar * 800
    at(start, cc(74, [38, 64, 82, 45][bar], 1, 2))
    chords[bar].forEach((key, i) => play(start + i * 7, 715, 1, key, i < 2 ? 77 : 49))
    lead[bar].forEach((key, i) => {
      if (key)
        play(
          start + i * 100 + (i % 2 ? 7 : 0),
          bar === 3 && i === 6 ? 220 : 128,
          2,
          key,
          [115, 81, 100, 78][i % 4],
        )
    })
  }
  return score
}
