// Original mono PCM16 at 22,050 Hz. No files outside the project are inputs.
import { soundfont, wave } from "../src/samples.js";

const sin = (cycles) => Math.sin(2 * Math.PI * cycles);
const decay = (x) => Math.exp(-x);
function pcm(seconds, sample) {
  const count = Math.round(22050 * seconds);
  const bytes = new Uint8Array(count * 2);
  const view = new DataView(bytes.buffer);
  let seed = 46;
  for (let i = 0; i < count; ++i) {
    seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
    const gain = Math.min(1, i / 32, (count - 1 - i) / 320);
    const value = sample(i / 22050, seed / 2147483648 - 1);
    view.setInt16(i * 2, Math.round(13800 * value * gain), true);
  }
  return bytes;
}

const tom = (hz) => (t) =>
  sin(hz * t + 1.8 * (1 - decay(55 * t))) * decay(13 * t);
const metal = (fall) => (t, noise) =>
  (0.32 * noise + 0.21 * sin(6737 * t) + 0.16 * sin(4532 * t)) *
  decay(fall * t);
const drums = [
  [
    "Kick",
    36,
    0.32,
    (t) => sin(53 * t + 2.4 * (1 - decay(52 * t))) * decay(12 * t),
  ],
  ["Snare", 38, 0.2, (t, n) => (n * 0.7 + 0.42 * sin(187 * t)) * decay(21 * t)],
  ["Hat", 42, 0.09, metal(52)],
  ["Open", 46, 0.32, metal(10)],
  [
    "Clap",
    39,
    0.21,
    (t, n) => n * decay(24 * (t < 0.036 ? t % 0.012 : t - 0.036)),
  ],
  ["Low", 41, 0.27, tom(103)],
  ["High", 45, 0.22, tom(155)],
  ["Ride", 49, 0.39, metal(7)],
];
export const kit = drums.map(([name, key]) => ({
  name,
  key,
  path: `Kit/Hits/${name}.wav`,
}));
const preset = (zones) =>
  new TextEncoder().encode(
    `<DecentSampler><groups release="0.08"><group>\n${zones.join("\n")}\n</group></groups></DecentSampler>\n`,
  );

export function originals() {
  const keys = pcm(
    1.2,
    (t) =>
      (0.63 * sin(261.626 * t) + 0.2 * sin(523.252 * t) + 0.12 * sin(786 * t)) *
      (1 - decay(215 * t)) *
      decay(3.7 * t),
  );
  const bell = pcm(
    0.9,
    (t) =>
      (0.57 * sin(523.251 * t) + 0.2 * sin(1050 * t) + 0.16 * sin(1992 * t)) *
      decay(5 * t),
  );
  const files = {
    "Keys/Reed.sf2": soundfont(keys, "Reed"),
    "Bells/Halo.dspreset": preset([
      '  <sample path="Chime.wav" rootNote="72" loNote="60" hiNote="96"/>',
    ]),
    "Bells/Chime.wav": wave(bell),
    "Kit/Pocket.dspreset": preset(
      kit.map(
        ({ name, key }) =>
          `  <sample path="Hits/${name}.wav" rootNote="${key}" loNote="${key}" hiNote="${key}"/>`,
      ),
    ),
  };
  drums.forEach(([, , seconds, sample], i) => {
    files[kit[i].path] = wave(pcm(seconds, sample));
  });
  return files;
}
