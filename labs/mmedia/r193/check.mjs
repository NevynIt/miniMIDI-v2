import { run, source } from "./run.mjs";
import { frames, render, wav } from "./sampler.mjs";
import { portable } from "./portable.mjs";
import { originals } from "../r142/sources.js";
import assert from "node:assert/strict";
import fs from "node:fs";
import { createHash } from "node:crypto";
const hash = (a) => createHash("sha256").update(a).digest("hex");
const dir = process.argv[2];
if (process.argv[3]) {
  const path = process.argv[3];
  const count = (fs.statSync(path).size - 44) / 2;
  for (const stream of [false, true]) {
    const begin = performance.now();
    const s = source(path, stream);
    const pcm = render(new Map([[0, s]]), [{ slot: 0 }], count).record;
    const ms = performance.now() - begin;
    s.close();
    assert.deepEqual(wav(pcm), new Uint8Array(fs.readFileSync(path)));
    console.log(
      "native",
      stream ? "stream" : "preload",
      count,
      ms,
      hash(wav(pcm)),
      s.stats(),
    );
  }
  process.exit(0);
}
const data = Int16Array.from(
  { length: 96000 },
  (_, i) => Math.sin(i * 0.05) * 19000,
);
for (const [id, p] of [
  [0, data],
  [1, data.slice().reverse()],
])
  fs.writeFileSync(dir + "/" + id + ".wav", wav(p), { flag: "wx" });
const test = {
  slot: 0,
  flip: 1,
  pitch: 7,
  start: 10,
  length: 5000,
  gate: 91000,
  loop: true,
  reverse: true,
  slices: 4,
  slice: 1,
  choke: 1,
  filter: 0.25,
  drive: 1.75,
  attack: 800,
  release: 1200,
};
for (const events of [
  [{ slot: 0 }],
  [test, { ...test, flip: 255, at: 417, gate: 41000 }],
]) {
  const plan = { events, frames: data.length };
  const a = run(dir, plan, false),
    b = run(dir, plan, true);
  assert.deepEqual(a.bytes, b.bytes);
  if (events.length === 1) assert.deepEqual(a.bytes, wav(data));
  console.log(hash(a.bytes), JSON.stringify([a.metrics, b.metrics]));
}
const bank = new Map([
  [0, { n: 8, get: (i) => 100 * (i + 1) }],
  [1, { n: 8, get: (i) => -100 * (i + 1) }],
]);
const hit = (opts, n = 4) => [
  ...render(bank, [{ slot: 0, ...opts }], n).record,
];
assert.deepEqual(hit({ flip: 1, pitch: 12 }), [-100, -300, -500, -700]);
assert.deepEqual(
  hit({
    slices: 2,
    slice: 1,
    start: 1,
    length: 2,
    reverse: true,
    loop: true,
    gate: 4,
  }),
  [700, 600, 700, 600],
);
assert.deepEqual(hit({ attack: 2, gate: 4, release: 2 }), [50, 200, 300, 200]);
assert.deepEqual(hit({ filter: 0.5 }), [50, 125, 213, 306]);
assert(hit({ drive: 4 })[0] > 300);
assert.deepEqual(
  [
    ...render(
      bank,
      [
        { slot: 0, choke: 1 },
        { at: 2, slot: 1, choke: 1 },
      ],
      4,
    ).record,
  ],
  [100, 200, -100, -200],
);
for (const o of [
  { slot: 2 },
  { pitch: 40 },
  { start: 9 },
  { length: 0 },
  { slice: 1 },
  { drive: NaN },
])
  assert.throws(() => hit(o));
assert.throws(() => render(bank, Array(17).fill({ slot: 0 }), 4));
assert.throws(() => frames(wav(data), 44));
const files = originals();
for (const path of ["Light.sf2", "Wood.dspreset"]) {
  const before = hash(files.get(path)),
    kit = portable(files, path);
  assert.equal(hash(kit.original.get(path)), before);
  const preset = [...kit.prepared.keys()].find((x) => x.endsWith(".dspreset"));
  assert.equal(
    hash(portable(kit.prepared, preset).recording),
    hash(kit.recording),
  );
  console.log(path, before, preset, hash(kit.recording));
  fs.writeFileSync(dir + "/" + path + ".wav", kit.recording, { flag: "wx" });
}
