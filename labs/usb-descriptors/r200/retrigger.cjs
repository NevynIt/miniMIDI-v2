const assert = require("node:assert/strict");
const { renderScene, example, copper } = require("./runtime.cjs");
const bank = new Map(
  [4096, -8192, 2048].map((x, i) => [i, new Int16Array(96000).fill(x)]),
);
const hit = (sample, delay = 0, vel = 127) => ({
  sample,
  delay,
  key: 72,
  vel,
  gate: 6,
});
for (const rhythm of [false, true]) {
  const song = example(rhythm),
    bytes = new Uint8Array(rhythm ? 169092 : 160780);
  if (!rhythm) bytes.set(copper, 0x26d14);
  const project = { song, bytes, bank },
    scene = { chains: song.tracks.map(() => [0]) };
  for (const t of song.tracks) {
    const p = t.patterns[0];
    p.end = 3;
    for (const s of p.steps) {
      s.notes = [];
      s.prob = 7;
    }
  }
  const i = rhythm ? 0 : 2;
  const lane = song.tracks[i].patterns[0];
  lane.end = 1;
  lane.steps[0].notes = [hit(0), hit(0, 3, 64)];
  lane.steps[1].notes = [hit(1, 1)];
  song.tracks[i + 1].patterns[0].steps[0].notes = [hit(2)];
  for (const missing of [false, true]) {
    if (missing) bank.delete(1);
    const { pcm, stats } = renderScene(project, scene);
    assert.equal(pcm.length, 24000);
    assert.equal(stats.cuts, missing ? 4 : 5);
    for (let f = 0; f < pcm.length; f++) {
      const k = f % 12000;
      const a =
        k < 3000 ? 4096 : k < 7000 ? (4096 * 64) / 127 : missing ? 0 : -8192;
      const expected = Math.fround(
        0.76 *
          Math.tanh(Math.fround(Math.fround(a / 32768) + 2048 / 32768) * 0.55),
      );
      assert.equal(pcm[f], expected, "sample at frame " + f);
    }
    console.log(
      rhythm ? "Rhythm" : "Tracks",
      missing ? "missing flip" : "flip",
      stats.cuts,
      "cuts, 24000 exact frames incl. independent sustain",
    );
  }
  bank.set(1, new Int16Array(96000).fill(-8192));
  if (!rhythm) {
    const chord = song.tracks[0].patterns[0].steps[0];
    chord.notes = [48, 55, 60].map((key) => ({ ...hit(0), key, gate: 24 }));
    const dry = renderScene({ ...project, solo: 0 }, scene).pcm;
    assert(dry.some((x) => x));
    const mix = renderScene(project, scene).pcm;
    const soloSamples = renderScene({ ...project, solo: i }, scene).pcm;
    const linear = (x) => Math.atanh(x / 0.76) / 0.55;
    for (let f = 0; f < mix.length; f++)
      assert(
        Math.abs(
          linear(mix[f]) -
            linear(dry[f]) -
            linear(soloSamples[f % soloSamples.length]) -
            2048 / 32768,
        ) < 1e-6,
      );
    console.log("Tracks chord preserved throughout 24000 mixed frames");
  }
}
