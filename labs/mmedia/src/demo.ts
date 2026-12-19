import { soundfont, wave } from "./samples.js";
import type { Files } from "./scan";

// Short original tones. Each partial has its own pitch, level and decay.
function tone(partials: readonly (readonly number[])[]) {
  const pcm = new Uint8Array(22050 * 2 * 2);
  const view = new DataView(pcm.buffer);
  for (let i = 0; i < pcm.length / 2; i++) {
    const t = i / 22050;
    let v = 0;
    for (const [ratio, level, decay] of partials)
      v +=
        level *
        Math.sin(2 * Math.PI * 261.626 * ratio * t) *
        Math.exp(-decay * t);
    const fade = Math.min(1, t / 0.006, (2 - t) / 0.08);
    view.setInt16(i * 2, Math.round(v * fade * 14500), true);
  }
  return pcm;
}

// Reuse the guide's illustrations without associating demo tones with a pack.
export const demoTiles = new Map([
  ["Glass Bells.dsbundle", [2, 0.25, 0.25]],
  ["Keys/Cloud Keys.sf2", [2, 74.875, 0.25]],
  ["Keys/Copper Pluck.sf2", [2, 0.25, 74.875]],
]);

export function demoFiles() {
  const files: Files = new Map();
  function add(path: string, data: BlobPart) {
    files.set(path, new File([data], path.split("/").pop()!));
  }
  for (const [name, partials] of [
    [
      "Bright",
      [
        [1, 0.56, 1.9],
        [2, 0.25, 3],
        [4.02, 0.17, 4],
        [6.4, 0.11, 6],
      ],
    ],
    [
      "Soft",
      [
        [1, 0.62, 2.8],
        [2.01, 0.09, 5],
        [2.99, 0.12, 4],
      ],
    ],
  ] as const) {
    add(`Glass Bells.dsbundle/${name}.wav`, wave(tone(partials)));
    add(
      `Glass Bells.dsbundle/${name}.dspreset`,
      `<DecentSampler><groups><group><sample path="${name}.wav" rootNote="60" loNote="36" hiNote="84"/></group></groups></DecentSampler>`,
    );
  }
  const keys = tone([
    [1, 0.63, 1.8],
    [1.003, 0.22, 1.6],
    [3, 0.22, 3.8],
    [5, 0.08, 7],
  ]);
  const pluck = tone([
    [1, 0.57, 4.8],
    [2, 0.36, 5],
    [3, 0.23, 7],
    [4, 0.2, 9],
    [7, 0.14, 14],
  ]);
  add("Keys/Cloud Keys.sf2", soundfont(keys, "Cloud Keys"));
  add("Keys/Copper Pluck.sf2", soundfont(pluck, "Copper Pluck"));
  return files;
}
