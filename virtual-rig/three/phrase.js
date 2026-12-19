export const pitches = [60, 62, 64, 65, 67, 69, 71, 72]
export const names = ['C4', 'D4', 'E4', 'F4', 'G4', 'A4', 'B4', 'C5']
export const note = (key, on) => [on ? 0x90 : 0x80, key, on ? 96 : 0]

// [start in ms, length in ms, MIDI key]. The chord has three equal timestamps.
export const phrase = [
  [0, 360, 60], [0, 360, 64], [0, 360, 67],
  [500, 140, 72], [750, 140, 69], [1000, 360, 65],
  [1500, 360, 64], [1500, 360, 67], [1500, 360, 72],
].flatMap(([at, length, key]) => [
  { offset: at, bytes: note(key, true) },
  { offset: at + length, bytes: note(key, false) },
]).sort((a, b) => a.offset - b.offset)

export function scheduled(events, start) {
  return events.map(({ offset, bytes }) => ({ due: start + offset, bytes }))
}
