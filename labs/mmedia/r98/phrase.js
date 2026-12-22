// A two-bar bank audition, separate from the bank and the concert score.
// [sixteenth, ID, velocity, optional MIDI key]. Leave a gap for the SD bell.
export const hits = [
  [0, 0, 96],
  [0, 2, 64],
  [0, 8, 105, 62],
  [2, 2, 96],
  [3, 6, 64],
  [4, 1, 96],
  [4, 8, 91, 65],
  [6, 2, 64],
  [7, 0, 64],
  [8, 8, 102, 69],
  [9, 3, 96],
  [10, 5, 64],
  [11, 2, 32],
  [12, 1, 127],
  [12, 4, 64],
  [14, 9, 108, 72],
  [16, 0, 127],
  [16, 7, 64],
  [16, 8, 105, 74],
  [18, 2, 96],
  [19, 8, 76, 69],
  [20, 1, 96],
  [21, 6, 64],
  [22, 2, 96],
  [22, 8, 105, 65],
  [23, 3, 64],
  [24, 0, 96],
  [24, 8, 96, 62],
  [25, 2, 32],
  [26, 2, 64],
  [27, 2, 96],
  [28, 1, 127],
  [28, 2, 127],
  [29, 4, 96],
  [30, 9, 120, 74],
];
const beatFrames = (48000 * 60) / 120;
export const stepFrames = beatFrames / 4;

export function phrase(bank) {
  const mix = new Int32Array(32 * stepFrames);
  for (const [step, id, velocity, note] of hits) {
    const s = bank.get(id);
    if (!s) continue;
    const rate = 0.5 * 2 ** (((note ?? s.root) - s.root) / 12);
    const start = step * stepFrames;
    for (let i = 0; i * rate < s.pcm.length && start + i < mix.length; i++) {
      const index = i * rate,
        j = Math.floor(index);
      const a = s.pcm[j],
        b = s.pcm[j + 1] ?? 0;
      const frame = Math.trunc(a + (b - a) * (index - j));
      mix[start + i] += Math.trunc((frame * velocity) / 127);
    }
  }
  if (mix.some((x) => x > 32767 || x < -32768))
    throw Error("Phrase exceeds PCM16");
  return Int16Array.from(mix);
}
